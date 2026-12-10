#include "VggTagger.h"

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstring>

#include "core/Fft.h"

namespace prism::analysis
{
float roundToHalf (float x) noexcept
{
    if (! std::isfinite (x))
        return x;
    uint32_t f;
    std::memcpy (&f, &x, 4);
    const uint32_t sign = f & 0x80000000u;
    const float ax = std::abs (x);
    if (ax >= 65520.0f) // desborda en half
        return sign ? -INFINITY : INFINITY;
    if (ax < 5.9604645e-08f * 0.5f)
        return sign ? -0.0f : 0.0f;
    int e;
    std::frexp (ax, &e);             // ax = m·2^e, m en [0.5, 1)
    const int exp = std::max (e - 1, -14); // los subnormales de half tienen exponente fijo -14
    const float quantum = std::ldexp (1.0f, exp - 10);
    const float q = std::nearbyint (ax / quantum) * quantum; // redondeo al par más cercano (modo por defecto)
    return sign ? -q : q;
}

bool VggTagger::load (const PqnnFile& file)
{
    loaded = false;
    auto get = [&] (const std::string& n) { return file.find (n); };
    const auto* s0 = get ("bn0.scale");
    const auto* o0 = get ("bn0.shift");
    const auto* mel = get ("mel.basis");
    const auto* dw = get ("dense.kernel");
    const auto* db = get ("dense.bias");
    if (! s0 || ! o0 || ! mel || ! dw || ! db)
        return false;
    bn0Scale = s0->data[0];
    bn0Shift = o0->data[0];
    if (mel->dims.size() != 2 || mel->dims[0] != kMels || mel->dims[1] != kFftSize / 2 + 1)
        return false;
    melBasis = mel->data;

    for (int i = 0; i < 5; ++i)
    {
        const auto p = "conv" + std::to_string (i + 1);
        const auto b = "bn" + std::to_string (i + 1);
        const auto* k = get (p + ".kernel");
        const auto* bias = get (p + ".bias");
        const auto* sc = get (b + ".scale");
        const auto* sh = get (b + ".shift");
        if (! k || ! bias || ! sc || ! sh || k->dims.size() != 4 || k->dims[0] != 3 || k->dims[1] != 3)
            return false;
        auto& c = convs[(size_t) i];
        c.in = (int) k->dims[2];
        c.out = (int) k->dims[3];
        c.w = k->data; // disposición de TensorFlow: [ky][kx][in][out]
        c.bias = bias->data;
        c.bnScale = sc->data;
        c.bnShift = sh->data;
    }
    if (dw->dims.size() != 2 || dw->dims[1] != kNumTags)
        return false;
    denseW = dw->data;
    denseB = db->data;
    labels = file.getLabels();
    loaded = labels.size() == (size_t) kNumTags;
    return loaded;
}

std::vector<std::array<float, VggTagger::kMels>> VggTagger::logMel (const std::vector<float>& x) const
{
    std::vector<std::array<float, kMels>> out;
    const int n = (int) x.size();
    if (n == 0)
        return out;
    const int pad = kFftSize / 2;
    // Relleno por reflexión (numpy 'reflect': no repite el borde), como librosa con center=True
    auto sample = [&] (int i) -> double
    {
        i -= pad;
        if (n == 1) return x[0];
        const int period = 2 * (n - 1);
        i = ((i % period) + period) % period;
        if (i >= n) i = period - i;
        return x[(size_t) i];
    };
    const int frames = 1 + n / kHop;
    out.resize ((size_t) frames);

    std::vector<double> window (kFftSize);
    for (int i = 0; i < kFftSize; ++i)
        window[(size_t) i] = 0.5 - 0.5 * std::cos (2.0 * 3.14159265358979323846 * i / kFftSize); // Hann periódica

    std::vector<std::complex<double>> buf (kFftSize);
    std::vector<double> power (kFftSize / 2 + 1);
    for (int f = 0; f < frames; ++f)
    {
        for (int i = 0; i < kFftSize; ++i)
            buf[(size_t) i] = sample (f * kHop + i) * window[(size_t) i];
        prism::fft (buf, false);
        for (int k = 0; k <= kFftSize / 2; ++k)
            power[(size_t) k] = std::norm (buf[(size_t) k]);
        for (int m = 0; m < kMels; ++m)
        {
            const float* row = melBasis.data() + (size_t) m * (kFftSize / 2 + 1);
            double acc = 0.0;
            for (int k = 0; k <= kFftSize / 2; ++k)
                acc += row[k] * power[(size_t) k];
            out[(size_t) f][(size_t) m] = std::log10 (10000.0f * roundToHalf ((float) acc) + 1.0f);
        }
    }
    return out;
}

namespace
{
    struct FeatureMap
    {
        int h = 0, w = 0, c = 0;
        std::vector<float> d; // [h][w][c]
        float& at (int y, int x, int ch) { return d[((size_t) y * w + x) * c + ch]; }
        float at (int y, int x, int ch) const { return d[((size_t) y * w + x) * c + ch]; }
    };

    /** conv 3×3 'same' + bias + ReLU + BN (escala/desplazamiento plegados). */
    void convLayer (const FeatureMap& in, FeatureMap& out, int outC, const float* w, const float* bias,
                    const float* bnScale, const float* bnShift)
    {
        out.h = in.h;
        out.w = in.w;
        out.c = outC;
        out.d.assign ((size_t) out.h * out.w * outC, 0.0f);
        std::vector<float> acc ((size_t) outC);
        const int C = in.c;
        for (int y = 0; y < in.h; ++y)
            for (int x = 0; x < in.w; ++x)
            {
                std::copy (bias, bias + outC, acc.begin());
                for (int ky = 0; ky < 3; ++ky)
                {
                    const int iy = y + ky - 1;
                    if (iy < 0 || iy >= in.h) continue;
                    for (int kx = 0; kx < 3; ++kx)
                    {
                        const int ix = x + kx - 1;
                        if (ix < 0 || ix >= in.w) continue;
                        const float* src = &in.d[((size_t) iy * in.w + ix) * C];
                        const float* wk = w + ((size_t) (ky * 3 + kx) * C) * outC;
                        for (int ci = 0; ci < C; ++ci)
                        {
                            const float a = src[ci];
                            const float* wr = wk + (size_t) ci * outC;
                            float* accp = acc.data();
                            for (int o = 0; o < outC; ++o) // bucle interno contiguo: vectorizable
                                accp[o] += a * wr[o];
                        }
                    }
                }
                float* dst = &out.d[((size_t) y * out.w + x) * outC];
                for (int o = 0; o < outC; ++o)
                    dst[o] = std::max (0.0f, acc[(size_t) o]) * bnScale[o] + bnShift[o];
            }
    }

    void maxPool (const FeatureMap& in, FeatureMap& out, int ph, int pw, int sh, int sw)
    {
        out.h = (in.h - ph) / sh + 1;
        out.w = (in.w - pw) / sw + 1;
        out.c = in.c;
        out.d.assign ((size_t) out.h * out.w * out.c, 0.0f);
        for (int y = 0; y < out.h; ++y)
            for (int x = 0; x < out.w; ++x)
                for (int c = 0; c < in.c; ++c)
                {
                    float m = -INFINITY;
                    for (int dy = 0; dy < ph; ++dy)
                        for (int dx = 0; dx < pw; ++dx)
                            m = std::max (m, in.at (y * sh + dy, x * sw + dx, c));
                    out.at (y, x, c) = m;
                }
    }
} // namespace

std::array<float, VggTagger::kNumTags> VggTagger::predictPatch (const std::array<float, kMels>* patch, std::vector<float>* pool5) const
{
    std::array<float, kNumTags> probs {};
    if (! loaded)
        return probs;

    FeatureMap a, b;
    a.h = kPatchFrames;
    a.w = kMels;
    a.c = 1;
    a.d.resize ((size_t) kPatchFrames * kMels);
    for (int t = 0; t < kPatchFrames; ++t)
        for (int m = 0; m < kMels; ++m)
            a.d[(size_t) t * kMels + m] = patch[t][(size_t) m] * bn0Scale + bn0Shift;

    static constexpr int pools[5][4] = { { 4, 1, 2, 2 }, { 2, 2, 2, 2 }, { 2, 2, 2, 2 }, { 2, 2, 2, 2 }, { 4, 4, 4, 4 } };
    for (int i = 0; i < 5; ++i)
    {
        const auto& c = convs[(size_t) i];
        convLayer (a, b, c.out, c.w.data(), c.bias.data(), c.bnScale.data(), c.bnShift.data());
        maxPool (b, a, pools[i][0], pools[i][1], pools[i][2], pools[i][3]);
    }
    if (pool5 != nullptr)
        *pool5 = a.d;

    const size_t flat = a.d.size();
    if (flat * kNumTags != denseW.size())
        return probs;
    for (int o = 0; o < kNumTags; ++o)
    {
        double z = denseB[(size_t) o];
        for (size_t i = 0; i < flat; ++i)
            z += (double) a.d[i] * denseW[i * kNumTags + (size_t) o];
        probs[(size_t) o] = (float) (1.0 / (1.0 + std::exp (-z)));
    }
    return probs;
}

int VggTagger::predict (const std::vector<float>& audio16k, std::array<float, kNumTags>& mean) const
{
    mean.fill (0.0f);
    if (! loaded || audio16k.empty())
        return 0;
    auto mel = logMel (audio16k);
    // Audio corto: repetir hasta completar un parche (como 'repeat-pad' en el entrenamiento)
    if ((int) mel.size() < kPatchFrames)
    {
        const size_t n = mel.size();
        while ((int) mel.size() < kPatchFrames)
            mel.push_back (mel[mel.size() % n]);
    }
    int used = 0;
    std::vector<double> acc ((size_t) kNumTags, 0.0);
    for (size_t start = 0; start + kPatchFrames <= mel.size(); start += kPatchFrames)
    {
        // Saltar parches casi silenciosos (log-mel medio muy bajo)
        double energy = 0.0;
        for (int t = 0; t < kPatchFrames; ++t)
            for (float v : mel[start + (size_t) t])
                energy += v;
        if (energy / (kPatchFrames * kMels) < 0.02)
            continue;
        const auto p = predictPatch (&mel[start]);
        for (int i = 0; i < kNumTags; ++i)
            acc[(size_t) i] += p[(size_t) i];
        ++used;
    }
    if (used > 0)
        for (int i = 0; i < kNumTags; ++i)
            mean[(size_t) i] = (float) (acc[(size_t) i] / used);
    return used;
}

} // namespace prism::analysis
