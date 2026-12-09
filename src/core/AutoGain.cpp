#include "AutoGain.h"

#include <algorithm>
#include <cmath>
#include <complex>

namespace prism
{
namespace
{
    constexpr double kPi = 3.14159265358979323846;

    std::complex<double> biquadAt (const double b[3], const double a[3], double w)
    {
        const std::complex<double> z1 = std::polar (1.0, -w);
        const auto z2 = z1 * z1;
        return (b[0] + b[1] * z1 + b[2] * z2) / (a[0] + a[1] * z1 + a[2] * z2);
    }
} // namespace

double kWeightingMagnitude (double freqHz)
{
    // Coeficientes publicados en ITU-R BS.1770-4 para 48 kHz.
    static const double b1[3] { 1.53512485958697, -2.69169618940638, 1.19839281085285 };
    static const double a1[3] { 1.0, -1.69065929318241, 0.73248077421585 };
    static const double b2[3] { 1.0, -2.0, 1.0 };
    static const double a2[3] { 1.0, -1.99004745483398, 0.99007225036621 };
    const double w = 2.0 * kPi * std::clamp (freqHz, 1.0, 23999.0) / 48000.0;
    return std::abs (biquadAt (b1, a1, w) * biquadAt (b2, a2, w));
}

double estimateAutoGainDb (const CurveModel& curve, int numChannels)
{
    if (! curve.anyEnabled())
        return 0.0;

    constexpr int kPoints = 480; // 48 por octava aprox. entre 20 Hz y 20 kHz
    const double fMax = std::min (20000.0, 0.49 * curve.getSampleRate());
    const double logLo = std::log (20.0), logHi = std::log (fMax);

    double num = 0.0, den = 0.0;
    for (int i = 0; i < kPoints; ++i)
    {
        // Puntos equiespaciados en log-frecuencia = misma energía por banda para ruido rosa
        const double f = std::exp (logLo + (logHi - logLo) * (i + 0.5) / kPoints);
        const double kw = kWeightingMagnitude (f);
        const double weight = kw * kw;
        const auto d = curve.domains (f);

        double power;
        if (numChannels < 2)
            power = d.mono * d.mono;
        else
            power = 0.5 * (d.left * d.left + d.right * d.right)
                    * (0.8 * d.mid * d.mid + 0.2 * d.side * d.side);

        num += weight * power;
        den += weight;
    }
    const double ratio = num / den;
    if (! (ratio > 0.0) || ! std::isfinite (ratio))
        return 0.0;
    return std::clamp (-10.0 * std::log10 (ratio), -24.0, 24.0);
}

} // namespace prism
