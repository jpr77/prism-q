#include "Loudness.h"

#include <algorithm>
#include <cmath>

namespace prism::analysis
{
namespace
{
    constexpr double kPi = 3.14159265358979323846;

    struct Biquad
    {
        double b0, b1, b2, a1, a2;
        double z1 = 0, z2 = 0;
        double tick (double x)
        {
            const double y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2;
            z2 = b2 * x - a2 * y;
            return y;
        }
    };

    // Diseño de la ponderación K para cualquier fs (mismas constantes analógicas que libebur128).
    Biquad preFilter (double fs)
    {
        const double f0 = 1681.974450955533, G = 3.999843853973347, Q = 0.7071752369554196;
        const double K = std::tan (kPi * f0 / fs);
        const double Vh = std::pow (10.0, G / 20.0);
        const double Vb = std::pow (Vh, 0.4996667741545416);
        const double a0 = 1.0 + K / Q + K * K;
        return { (Vh + Vb * K / Q + K * K) / a0, 2.0 * (K * K - Vh) / a0, (Vh - Vb * K / Q + K * K) / a0,
                 2.0 * (K * K - 1.0) / a0, (1.0 - K / Q + K * K) / a0 };
    }

    Biquad rlbFilter (double fs)
    {
        const double f0 = 38.13547087602444, Q = 0.5003270373238773;
        const double K = std::tan (kPi * f0 / fs);
        const double a0 = 1.0 + K / Q + K * K;
        return { 1.0, -2.0, 1.0, 2.0 * (K * K - 1.0) / a0, (1.0 - K / Q + K * K) / a0 };
    }

    double toLufs (double meanSquare) { return meanSquare > 0.0 ? -0.691 + 10.0 * std::log10 (meanSquare) : -144.0; }

    /** Energía (suma de canales) por bloque de `block` muestras, con paso `step`. */
    std::vector<double> blockEnergies (const std::vector<std::vector<double>>& chans, size_t block, size_t step)
    {
        std::vector<double> e;
        if (chans.empty()) return e;
        const size_t n = chans[0].size();
        if (n < block) return e;
        // Sumas acumuladas de x² por canal para calcular bloques en O(1)
        std::vector<double> cum (n + 1, 0.0);
        for (const auto& c : chans)
            for (size_t i = 0; i < n; ++i)
                cum[i + 1] += c[i] * c[i];
        for (size_t i = 1; i <= n; ++i)
            cum[i] += cum[i - 1];
        for (size_t s = 0; s + block <= n; s += step)
            e.push_back ((cum[s + block] - cum[s]) / (double) block);
        return e;
    }
} // namespace

std::vector<double> kWeight (const std::vector<float>& x, double fs)
{
    auto a = preFilter (fs);
    auto b = rlbFilter (fs);
    std::vector<double> y (x.size());
    for (size_t i = 0; i < x.size(); ++i)
        y[i] = b.tick (a.tick (x[i]));
    return y;
}

LoudnessResult measureLoudness (const std::vector<float>& left, const std::vector<float>& right, double fs)
{
    LoudnessResult r;
    std::vector<std::vector<double>> chans;
    if (! left.empty()) chans.push_back (kWeight (left, fs));
    if (! right.empty() && right.size() == left.size()) chans.push_back (kWeight (right, fs));
    if (chans.empty())
        return r;

    // Integrada: bloques de 400 ms con 75 % de solapamiento
    const auto block = (size_t) std::llround (0.4 * fs);
    const auto step = (size_t) std::llround (0.1 * fs);
    const auto e = blockEnergies (chans, block, step);
    std::vector<double> gated;
    for (double v : e)
    {
        r.maxMomentaryLufs = std::max (r.maxMomentaryLufs, toLufs (v));
        if (toLufs (v) > -70.0) gated.push_back (v);
    }
    if (! gated.empty())
    {
        double mean = 0.0;
        for (double v : gated) mean += v;
        const double relGate = toLufs (mean / (double) gated.size()) - 10.0;
        double sum = 0.0;
        size_t count = 0;
        for (double v : gated)
            if (toLufs (v) > relGate) { sum += v; ++count; }
        if (count > 0)
            r.integratedLufs = toLufs (sum / (double) count);
    }

    // Corto plazo (3 s) y LRA (EBU Tech 3342)
    const auto st = blockEnergies (chans, (size_t) std::llround (3.0 * fs), step);
    std::vector<double> stGated;
    for (double v : st)
    {
        const double l = toLufs (v);
        r.shortTermLufs.push_back ((float) l);
        r.maxShortTermLufs = std::max (r.maxShortTermLufs, l);
        if (l > -70.0) stGated.push_back (v);
    }
    if (stGated.size() >= 2)
    {
        double mean = 0.0;
        for (double v : stGated) mean += v;
        const double relGate = toLufs (mean / (double) stGated.size()) - 20.0;
        std::vector<double> vals;
        for (double v : stGated)
            if (toLufs (v) > relGate) vals.push_back (toLufs (v));
        if (vals.size() >= 2)
        {
            std::sort (vals.begin(), vals.end());
            auto pct = [&] (double p) { return vals[(size_t) std::llround (p * (double) (vals.size() - 1))]; };
            r.loudnessRange = pct (0.95) - pct (0.10);
        }
    }
    return r;
}

} // namespace prism::analysis
