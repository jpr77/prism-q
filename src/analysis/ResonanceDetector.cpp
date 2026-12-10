#include "ResonanceDetector.h"

#include <algorithm>
#include <cmath>
#include <complex>

#include "core/Fft.h"

namespace prism::analysis
{
namespace
{
    constexpr double kPi = 3.14159265358979323846;
    constexpr double kCellsPerOct = 48.0;

    double f0At (const PitchSummary& p, double t)
    {
        if (p.frames.empty()) return 0.0;
        const double dt = p.frames.size() > 1 ? p.frames[1].timeSec - p.frames[0].timeSec : 0.02;
        const auto i = (size_t) std::clamp ((long) std::llround (t / dt), 0L, (long) p.frames.size() - 1);
        return p.frames[i].f0;
    }

} // namespace

ResonanceReport detectResonances (const std::vector<float>& x, double fs, const PitchSummary& pitch)
{
    ResonanceReport rep;
    const int N = nextPowerOfTwo ((int) (fs * 0.17));
    const int hop = N / 4;
    if ((int) x.size() < N * 2) return rep;

    const double fLo = 60.0, fHi = std::min (16000.0, 0.45 * fs);
    const int C = (int) std::floor (std::log2 (fHi / fLo) * kCellsPerOct);
    auto cellFreq = [&] (double c) { return fLo * std::pow (2.0, c / kCellsPerOct); };
    const double binHz = fs / N;

    std::vector<double> w ((size_t) N);
    for (int i = 0; i < N; ++i) w[(size_t) i] = 0.5 - 0.5 * std::cos (2 * kPi * i / N);
    std::vector<std::complex<double>> buf ((size_t) N);
    std::vector<double> P ((size_t) N / 2 + 1);

    // Compuerta de actividad por frame (-40 dB respecto del frame más fuerte)
    std::vector<double> frameE;
    double maxE = 0;
    for (size_t s = 0; s + (size_t) N <= x.size(); s += (size_t) hop)
    {
        double e = 0;
        for (int i = 0; i < N; ++i) e += (double) x[s + (size_t) i] * x[s + (size_t) i];
        frameE.push_back (e / N);
        maxE = std::max (maxE, e / N);
    }

    // 1) Espectro por celdas de 1/48 oct para cada frame activo (potencia media de los bins de la celda)
    std::vector<std::vector<float>> frames; // dB
    std::vector<double> frameTime;
    size_t fi = 0;
    for (size_t s = 0; s + (size_t) N <= x.size(); s += (size_t) hop, ++fi)
    {
        if (frameE[fi] < maxE * 1e-4 || frameE[fi] < 1e-9) continue;
        for (int i = 0; i < N; ++i) buf[(size_t) i] = x[s + (size_t) i] * w[(size_t) i];
        prism::fft (buf, false);
        for (int k = 0; k <= N / 2; ++k) P[(size_t) k] = std::norm (buf[(size_t) k]);
        std::vector<float> cells ((size_t) C);
        for (int c = 0; c < C; ++c)
        {
            const double lo = cellFreq (c - 0.5), hi = cellFreq (c + 0.5);
            const int k0 = std::max (1, (int) std::ceil (lo / binHz)), k1 = std::min (N / 2, (int) std::floor (hi / binHz));
            double p = 0;
            if (k1 >= k0) { for (int k = k0; k <= k1; ++k) p += P[(size_t) k]; p /= (k1 - k0 + 1); }
            else
            {
                const double kf = cellFreq (c) / binHz;
                const int k = std::clamp ((int) kf, 1, N / 2 - 1);
                p = P[(size_t) k] + (kf - k) * (P[(size_t) k + 1] - P[(size_t) k]);
            }
                        cells[(size_t) c] = (float) (10.0 * std::log10 (p + 1e-20));
        }
        frames.push_back (std::move (cells));
        frameTime.push_back ((double) (s + (size_t) N / 2) / fs);
    }
    const int F = (int) frames.size();
    if (F < 4) return rep;

    // 2) Espectro "de fondo": percentil 20 por celda (lo presente ≥ 80 % del tiempo). Los parciales de
    //    notas que aparecen y desaparecen se desvanecen; una resonancia colorea también el ruido, la
    //    reverberación y todo lo que pasa por ella, así que permanece. Envolvente: mediana en ±1/6 oct.
    std::vector<double> L ((size_t) C), E ((size_t) C), prom ((size_t) C);
    {
        std::vector<float> col ((size_t) F);
        for (int c = 0; c < C; ++c)
        {
            for (int f = 0; f < F; ++f) col[(size_t) f] = frames[(size_t) f][(size_t) c];
            const auto k = (size_t) (0.2 * (F - 1));
            std::nth_element (col.begin(), col.begin() + (long) k, col.end());
            L[(size_t) c] = col[k];
        }
    }
    std::vector<double> tmp;
    auto medianAround = [&] (const auto& v, int c)
    {
        tmp.clear();
        for (int d = -8; d <= 8; ++d) if (c + d >= 0 && c + d < C) tmp.push_back (v[(size_t) (c + d)]);
        std::nth_element (tmp.begin(), tmp.begin() + (long) tmp.size() / 2, tmp.end());
        return tmp[tmp.size() / 2];
    };
    for (int c = 0; c < C; ++c) E[(size_t) c] = medianAround (L, c);
    for (int c = 0; c < C; ++c) prom[(size_t) c] = L[(size_t) c] - E[(size_t) c];

    // 3) Candidatos: máximos locales de prominencia en el espectro de largo plazo
    std::vector<Resonance> cands;
    for (int c = 2; c + 2 < C; ++c)
    {
        if (prom[(size_t) c] < 4.0) continue;
        if (prom[(size_t) c] < prom[(size_t) c - 1] || prom[(size_t) c] < prom[(size_t) c + 1]) continue;
        Resonance r;
        // Frecuencia: centroide de potencia de las celdas ±1
        double ws = 0, fsum = 0;
        for (int d = -1; d <= 1; ++d)
        {
            const double pw = std::pow (10.0, prom[(size_t) (c + d)] / 10.0);
            ws += pw; fsum += pw * cellFreq (c + d);
        }
        r.freqHz = fsum / ws;
        r.prominenceDb = prom[(size_t) c];
        int lo = c, hi = c;
        while (lo > 0 && prom[(size_t) lo - 1] > 0.5 * prom[(size_t) c]) --lo;
        while (hi + 1 < C && prom[(size_t) hi + 1] > 0.5 * prom[(size_t) c]) ++hi;
        const double bw = cellFreq (hi + 0.5) - cellFreq (lo - 0.5);
        r.q = std::clamp (r.freqHz / std::max (bw, 1e-3), 1.0, 30.0);

        // Persistencia (frames donde la celda sobresale ≥ 3 dB de su entorno) y relación con los armónicos de la nota que suena (YIN)
        int present = 0, voicedFrames = 0, harmonicFrames = 0, freeFrames = 0, presentFree = 0;
        const double tol = std::max (0.025 * r.freqHz, 0.5 * bw);
        for (int f = 0; f < F; ++f)
        {
            const auto& fr = frames[(size_t) f];
            double m = -400;
            for (int d = -1; d <= 1; ++d) m = std::max (m, (double) fr[(size_t) (c + d)]);
            const bool stands = m - medianAround (fr, c) >= 3.0;
            if (stands) ++present;
            const double f0 = f0At (pitch, frameTime[(size_t) f]);
            if (f0 > 0)
            {
                ++voicedFrames;
                const double k = std::round (r.freqHz / f0);
                const double dist = std::abs (r.freqHz - k * f0);
                if (k >= 1 && k <= 40 && dist <= tol) ++harmonicFrames;
                // Diagnóstico (Fase 5): frames en los que ningún armónico cae cerca de la celda
                if (k >= 1 && dist > 1.5 * tol)
                {
                    ++freeFrames;
                    if (stands) ++presentFree;
                }
            }
        }
        r.persistence = (double) present / F;
        r.harmonicFraction = voicedFrames > F / 4 ? (double) harmonicFrames / voicedFrames : 0.0;
        r.freeFramePresence = freeFrames >= 8 ? (double) presentFree / freeFrames : -1.0;
        r.severity = r.prominenceDb * r.persistence;
        if (r.persistence >= 0.4)
            cands.push_back (r);
    }

    // 4) Familias armónicas: múltiplo entero (2..10) de un candidato más grave y comparable
    std::sort (cands.begin(), cands.end(), [] (const Resonance& a, const Resonance& b) { return a.freqHz < b.freqHz; });
    std::vector<int> familySize (cands.size(), 0);
    for (size_t i = 0; i < cands.size(); ++i)
        for (size_t j = 0; j < i; ++j)
        {
            const double ratio = cands[i].freqHz / cands[j].freqHz;
            const double k = std::round (ratio);
            if (k >= 2 && k <= 10 && std::abs (ratio - k) < 0.012 * k)
            {
                ++familySize[i];
                ++familySize[j];
            }
        }

    for (size_t i = 0; i < cands.size(); ++i)
    {
        // Un pico aislado no armónico es resonancia; una serie de ≥ 2 relaciones armónicas es timbre.
        // Fase 5: se evaluó aceptar como resonancia un pico que sobresale también en frames sin armónicos cercanos
        // (freeFramePresence) y afinar la tolerancia de coincidencia. Ambas variantes detectaban una resonancia que
        // coincide con armónicos en la mitad de las notas, pero añadían falsos positivos en melodías ricas en
        // armónicos, así que se mantiene el criterio de la Fase 2 y freeFramePresence queda como diagnóstico.
        const bool harmonic = cands[i].harmonicFraction >= 0.5 || familySize[i] >= 2;
        (harmonic ? rep.harmonicPeaks : rep.resonances).push_back (cands[i]);
    }
    auto bySeverity = [] (const Resonance& a, const Resonance& b) { return a.severity > b.severity; };
    std::sort (rep.resonances.begin(), rep.resonances.end(), bySeverity);
    std::sort (rep.harmonicPeaks.begin(), rep.harmonicPeaks.end(), bySeverity);
    if (rep.resonances.size() > 8) rep.resonances.resize (8);
    if (rep.harmonicPeaks.size() > 16) rep.harmonicPeaks.resize (16);
    return rep;
}

} // namespace prism::analysis
