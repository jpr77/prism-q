#pragma once

#include <algorithm>
#include <atomic>
#include <cmath>
#include <complex>
#include <random>
#include <vector>

#include "../../src/core/Fft.h"
#include "../../src/core/FilterEngine.h"

namespace prismtest
{
constexpr double kPi = 3.14159265358979323846;

/** Contador de asignaciones (definido en TestMain.cpp). */
std::atomic<long>& allocationCount();
std::atomic<bool>& trackAllocations();

struct StereoBuffer
{
    std::vector<double> l, r;
    explicit StereoBuffer (size_t n = 0) : l (n, 0.0), r (n, 0.0) {}
    size_t size() const { return l.size(); }
};

inline StereoBuffer whiteNoise (size_t n, unsigned seed, double amp = 0.25)
{
    std::mt19937 rng (seed);
    std::uniform_real_distribution<double> d (-amp, amp);
    StereoBuffer b (n);
    for (size_t i = 0; i < n; ++i)
    {
        b.l[i] = d (rng);
        b.r[i] = d (rng);
    }
    return b;
}

/** Procesa en bloques de tamaño fijo. */
inline void runEngine (prism::FilterEngine& e, StereoBuffer& b, int numCh, int block)
{
    for (size_t pos = 0; pos < b.size(); pos += (size_t) block)
    {
        const int n = (int) std::min ((size_t) block, b.size() - pos);
        double* ch[2] = { b.l.data() + pos, b.r.data() + pos };
        e.process (ch, numCh, n);
    }
}

inline double toDb (double x) { return 20.0 * std::log10 (std::max (x, 1.0e-300)); }

/** Magnitud del espectro (FFT de tamaño potencia de 2, relleno con ceros). */
inline std::vector<std::complex<double>> spectrum (const std::vector<double>& x, int fftSize)
{
    std::vector<std::complex<double>> buf ((size_t) fftSize);
    for (size_t i = 0; i < std::min (x.size(), (size_t) fftSize); ++i)
        buf[i] = x[i];
    prism::fft (buf, false);
    return buf;
}

inline prism::BandParams band (prism::FilterType t, double f, double g, double q, int slope = 1,
                               prism::Placement pl = prism::Placement::Stereo)
{
    prism::BandParams p;
    p.enabled = true;
    p.type = t;
    p.freqHz = f;
    p.gainDb = g;
    p.q = q;
    p.slope = slope;
    p.placement = pl;
    return p;
}

} // namespace prismtest
