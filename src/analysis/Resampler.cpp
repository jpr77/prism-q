#include "Resampler.h"

#include <algorithm>
#include <cmath>

namespace prism::analysis
{
namespace
{
    double besselI0 (double x)
    {
        double sum = 1.0, term = 1.0;
        for (int k = 1; k < 64; ++k)
        {
            term *= (x / (2.0 * k)) * (x / (2.0 * k));
            sum += term;
            if (term < sum * 1e-17)
                break;
        }
        return sum;
    }
} // namespace

std::vector<float> resample (const std::vector<float>& x, double fsIn, double fsOut)
{
    if (x.empty() || fsIn <= 0.0 || fsOut <= 0.0)
        return {};
    if (std::abs (fsIn - fsOut) < 1e-9)
        return x;

    constexpr double kZeroCrossings = 32.0;
    constexpr double kBeta = 9.0;     // Kaiser β ≈ 90 dB de rechazo
    constexpr int kTableRes = 512;    // puntos por unidad de muestra de entrada

    const double ratio = fsOut / fsIn;
    const double fc = 0.93 * std::min (1.0, ratio); // corte normalizado a Nyquist de entrada (margen de transición)
    const double halfWidth = kZeroCrossings / fc;   // en muestras de entrada
    const int tableSize = (int) std::ceil (halfWidth * kTableRes) + 2;

    std::vector<double> table ((size_t) tableSize);
    const double i0b = besselI0 (kBeta);
    for (int i = 0; i < tableSize; ++i)
    {
        const double d = (double) i / kTableRes;
        if (d > halfWidth) { table[(size_t) i] = 0.0; continue; }
        const double arg = 3.14159265358979323846 * fc * d;
        const double sinc = d == 0.0 ? 1.0 : std::sin (arg) / arg;
        const double r = d / halfWidth;
        table[(size_t) i] = fc * sinc * besselI0 (kBeta * std::sqrt (std::max (0.0, 1.0 - r * r))) / i0b;
    }
    auto h = [&] (double d)
    {
        d = std::abs (d) * kTableRes;
        const int i = (int) d;
        if (i + 1 >= tableSize) return 0.0;
        const double f = d - i;
        return table[(size_t) i] + f * (table[(size_t) i + 1] - table[(size_t) i]);
    };

    const auto outLen = (size_t) std::floor ((double) x.size() * ratio);
    std::vector<float> y (outLen);
    const int n = (int) x.size();
    for (size_t o = 0; o < outLen; ++o)
    {
        const double t = (double) o / ratio;
        const int lo = std::max (0, (int) std::ceil (t - halfWidth));
        const int hi = std::min (n - 1, (int) std::floor (t + halfWidth));
        double acc = 0.0;
        for (int k = lo; k <= hi; ++k)
            acc += x[(size_t) k] * h (t - k);
        y[o] = (float) acc;
    }
    return y;
}

} // namespace prism::analysis
