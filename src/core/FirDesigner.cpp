#include "FirDesigner.h"

#include <cmath>
#include <complex>

#include "Fft.h"

namespace prism
{
namespace
{
    constexpr double kPi = 3.14159265358979323846;
    constexpr int kGridOversampling = 4;
    constexpr double kTukeyAlpha = 0.5;

    double tukey (int n, int length) noexcept
    {
        const double x = (double) n / (double) (length - 1);
        const double a = kTukeyAlpha;
        if (x < 0.5 * a)
            return 0.5 * (1.0 - std::cos (2.0 * kPi * x / a));
        if (x > 1.0 - 0.5 * a)
            return 0.5 * (1.0 - std::cos (2.0 * kPi * (1.0 - x) / a));
        return 1.0;
    }

    /** spectrum: valores reales en bins 0..N/2 de una malla de tamaño N. */
    void firFromSpectrum (const std::vector<double>& half, int gridSize, int length, std::vector<double>& out)
    {
        std::vector<std::complex<double>> buf ((size_t) gridSize);
        for (int k = 0; k <= gridSize / 2; ++k)
        {
            buf[(size_t) k] = half[(size_t) k];
            if (k > 0 && k < gridSize / 2)
                buf[(size_t) (gridSize - k)] = half[(size_t) k];
        }
        fft (buf, true); // real y simétrico -> respuesta al impulso real de fase cero

        const int M = (length - 1) / 2;
        out.assign ((size_t) length, 0.0);
        for (int n = -M; n <= M; ++n)
        {
            const auto idx = (size_t) ((n + gridSize) % gridSize);
            out[(size_t) (n + M)] = buf[idx].real() * tukey (n + M, length);
        }
        // Forzar simetría exacta (fase lineal estricta)
        for (int n = 0; n < M; ++n)
        {
            const double avg = 0.5 * (out[(size_t) n] + out[(size_t) (length - 1 - n)]);
            out[(size_t) n] = out[(size_t) (length - 1 - n)] = avg;
        }
    }
} // namespace

int linearPhaseLength (double sampleRate) noexcept
{
    return nextPowerOfTwo ((int) std::ceil (sampleRate * 0.17)) - 1;
}

void designZeroPhaseFir (const std::function<double (double)>& response, double sampleRate,
                         int length, std::vector<double>& out)
{
    const int grid = nextPowerOfTwo (length * kGridOversampling);
    std::vector<double> half ((size_t) grid / 2 + 1);
    for (int k = 0; k <= grid / 2; ++k)
        half[(size_t) k] = response (sampleRate * (double) k / (double) grid);
    firFromSpectrum (half, grid, length, out);
}

void designLinearPhaseSet (const CurveModel& curve, int numChannels, int length, LinearPhaseSet& out)
{
    const double fs = curve.getSampleRate();
    const int grid = nextPowerOfTwo (length * kGridOversampling);
    const size_t bins = (size_t) grid / 2 + 1;

    std::vector<double> ll (bins), rr (bins), lr (bins), rl (bins);
    bool cross = false;

    for (size_t k = 0; k < bins; ++k)
    {
        const double f = fs * (double) k / (double) grid;
        const auto d = curve.domains (f);
        if (numChannels < 2)
        {
            ll[k] = d.mono;
            continue;
        }
        // Etapa L/R seguida de etapa M/S, combinadas en una matriz 2x2 de filtros de fase cero.
        const double a = 0.5 * (d.mid + d.side);
        const double b = 0.5 * (d.mid - d.side);
        ll[k] = a * d.left;
        rr[k] = a * d.right;
        lr[k] = b * d.left;  // de L hacia la salida R
        rl[k] = b * d.right; // de R hacia la salida L
        if (std::abs (b) > 1.0e-12)
            cross = true;
    }

    out.length = length;
    out.latency = (length - 1) / 2;
    out.needsCross = cross;
    firFromSpectrum (ll, grid, length, out.hLL);
    if (numChannels >= 2)
    {
        firFromSpectrum (rr, grid, length, out.hRR);
        if (cross)
        {
            firFromSpectrum (lr, grid, length, out.hLR);
            firFromSpectrum (rl, grid, length, out.hRL);
        }
        else
        {
            out.hLR.clear();
            out.hRL.clear();
        }
    }
}

} // namespace prism
