#include "PitchTracker.h"

#include <algorithm>
#include <cmath>

namespace prism::analysis
{
PitchSummary trackPitch (const std::vector<float>& x)
{
    constexpr double fs = 16000.0;
    constexpr int W = 1024;           // ventana de integración (64 ms)
    constexpr int tauMin = 16;        // 1000 Hz
    constexpr int tauMax = 400;       // 40 Hz
    constexpr int hop = 320;          // 20 ms
    constexpr double threshold = 0.15;

    PitchSummary s;
    if ((int) x.size() < W + tauMax)
        return s;

    std::vector<double> d ((size_t) tauMax + 1), cmnd ((size_t) tauMax + 1);
    int active = 0, voiced = 0;
    double aperSum = 0.0;
    std::vector<double> f0s;

    for (size_t start = 0; start + W + tauMax <= x.size(); start += hop)
    {
        PitchFrame pf;
        pf.timeSec = (double) start / fs;
        double energy = 0.0;
        for (int j = 0; j < W; ++j)
            energy += (double) x[start + (size_t) j] * x[start + (size_t) j];
        if (10.0 * std::log10 (energy / W + 1e-20) < -55.0)
        {
            s.frames.push_back (pf);
            continue; // silencio: no cuenta como activo
        }
        ++active;

        for (int tau = 1; tau <= tauMax; ++tau)
        {
            double acc = 0.0;
            const float* a = &x[start];
            const float* b = &x[start + (size_t) tau];
            for (int j = 0; j < W; ++j)
            {
                const double diff = (double) a[j] - b[j];
                acc += diff * diff;
            }
            d[(size_t) tau] = acc;
        }
        cmnd[0] = 1.0;
        double running = 0.0;
        for (int tau = 1; tau <= tauMax; ++tau)
        {
            running += d[(size_t) tau];
            cmnd[(size_t) tau] = running > 0.0 ? d[(size_t) tau] * tau / running : 1.0;
        }

        int best = -1;
        for (int tau = tauMin; tau < tauMax; ++tau)
            if (cmnd[(size_t) tau] < threshold)
            {
                while (tau + 1 < tauMax && cmnd[(size_t) tau + 1] < cmnd[(size_t) tau])
                    ++tau;
                best = tau;
                break;
            }
        double minVal = 1.0;
        for (int tau = tauMin; tau <= tauMax; ++tau)
            minVal = std::min (minVal, cmnd[(size_t) tau]);
        pf.aperiodicity = minVal;
        aperSum += minVal;

        if (best > 0)
        {
            // Interpolación parabólica del mínimo
            const double y0 = cmnd[(size_t) best - 1], y1 = cmnd[(size_t) best], y2 = cmnd[(size_t) best + 1];
            const double den = y0 - 2.0 * y1 + y2;
            const double shift = std::abs (den) > 1e-12 ? 0.5 * (y0 - y2) / den : 0.0;
            pf.f0 = fs / ((double) best + std::clamp (shift, -1.0, 1.0));
            pf.aperiodicity = y1;
            f0s.push_back (pf.f0);
            ++voiced;
        }
        s.frames.push_back (pf);
    }

    if (active > 0)
    {
        s.voicedRatio = (double) voiced / active;
        s.meanAperiodicity = aperSum / active;
    }
    if (! f0s.empty())
    {
        std::sort (f0s.begin(), f0s.end());
        auto pct = [&] (double p) { return f0s[(size_t) std::llround (p * (double) (f0s.size() - 1))]; };
        s.medianF0 = pct (0.5);
        s.f0Low = pct (0.1);
        s.f0High = pct (0.9);
    }
    return s;
}

} // namespace prism::analysis
