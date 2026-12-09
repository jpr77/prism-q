#include "Fft.h"

#include <cmath>
#include <utility>

namespace prism
{
void fft (std::vector<std::complex<double>>& a, bool inverse)
{
    const size_t n = a.size();
    if (n < 2)
        return;

    // Permutación bit-reversal
    for (size_t i = 1, j = 0; i < n; ++i)
    {
        size_t bit = n >> 1;
        for (; j & bit; bit >>= 1)
            j ^= bit;
        j ^= bit;
        if (i < j)
            std::swap (a[i], a[j]);
    }

    const double sign = inverse ? 1.0 : -1.0;
    for (size_t len = 2; len <= n; len <<= 1)
    {
        const double ang = sign * 2.0 * 3.14159265358979323846 / (double) len;
        const size_t half = len / 2;
        for (size_t i = 0; i < n; i += len)
        {
            for (size_t k = 0; k < half; ++k)
            {
                // Twiddle calculado directamente: más preciso que la recurrencia para N grandes
                const std::complex<double> w (std::cos (ang * (double) k), std::sin (ang * (double) k));
                const auto u = a[i + k];
                const auto v = a[i + k + half] * w;
                a[i + k] = u + v;
                a[i + k + half] = u - v;
            }
        }
    }

    if (inverse)
        for (auto& x : a)
            x /= (double) n;
}

} // namespace prism
