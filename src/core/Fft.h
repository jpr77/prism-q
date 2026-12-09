// PRISM Q — FFT compleja radix-2 en double (para diseño y análisis fuera del hilo de audio).
#pragma once

#include <complex>
#include <vector>

namespace prism
{
/** FFT in situ. size debe ser potencia de 2. inverse = true aplica 1/N. */
void fft (std::vector<std::complex<double>>& data, bool inverse);

inline int nextPowerOfTwo (int n) noexcept
{
    int p = 1;
    while (p < n)
        p <<= 1;
    return p;
}

} // namespace prism
