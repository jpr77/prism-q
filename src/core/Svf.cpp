#include "Svf.h"

#include <algorithm>
#include <cmath>

namespace prism
{
namespace
{
    constexpr double kPi = 3.14159265358979323846;

    double prewarp (double freqHz, double sampleRate) noexcept
    {
        const double f = std::clamp (freqHz, kMinFreq, 0.499 * sampleRate);
        return std::tan (kPi * f / sampleRate);
    }

    void addSecondOrder (BandDesign& d, double g, double q, double m0, double m1, double m2) noexcept
    {
        auto& s = d.sections[d.numSections++];
        s.order = 2;
        s.g = g;
        s.k = 1.0 / q;
        s.m0 = m0;
        s.m1 = m1;
        s.m2 = m2;
        s.finalise();
    }

    void addFirstOrder (BandDesign& d, double g, bool highPass) noexcept
    {
        auto& s = d.sections[d.numSections++];
        s.order = 1;
        s.g = g;
        s.m0 = highPass ? 1.0 : 0.0;
        s.m1 = 0.0;
        s.m2 = highPass ? -1.0 : 1.0;
        s.finalise();
    }

    /** Cascada Butterworth de orden n; q del usuario escala la resonancia de la última sección. */
    void designCut (BandDesign& d, double g, int order, double userQ, bool highPass) noexcept
    {
        const double resonance = userQ / 0.7071067811865476;
        const int pairs = order / 2;

        if (order % 2 == 1)
            addFirstOrder (d, g, highPass);

        for (int i = 0; i < pairs; ++i)
        {
            // Ángulo del polo respecto al eje real negativo
            const double phi = (order % 2 == 0) ? (2.0 * i + 1.0) * kPi / (2.0 * order)
                                                : (i + 1.0) * kPi / order;
            double q = 1.0 / (2.0 * std::cos (phi));
            if (i == pairs - 1)
                q *= resonance; // la sección de mayor Q es la última (phi creciente)

            const double k = 1.0 / q;
            if (highPass)
                addSecondOrder (d, g, q, 1.0, -k, -1.0);
            else
                addSecondOrder (d, g, q, 0.0, 0.0, 1.0);
        }
    }
} // namespace

void designBand (const BandParams& p, double gainScale, double sampleRate, BandDesign& d) noexcept
{
    d.numSections = 0;
    const double q = std::clamp (p.q, kMinQ, kMaxQ);
    const double gainDb = std::clamp (effectiveGainDb (p.gainDb, gainScale), -2.0 * kMaxGainDb, 2.0 * kMaxGainDb);
    const double A = std::pow (10.0, gainDb / 40.0);
    const double g = prewarp (p.freqHz, sampleRate);

    switch (p.type)
    {
        case FilterType::Bell:
        {
            // H(s) = (s² + s·A/Q + 1) / (s² + s/(A·Q) + 1): ganancia exacta A² en fc, corte/realce simétricos.
            const double k = 1.0 / (q * A);
            addSecondOrder (d, g, 1.0 / k, 1.0, k * (A * A - 1.0), 0.0);
            break;
        }
        case FilterType::LowShelf:
        {
            // Forma de Simper: con s' = s·√A, H = (s'² + k·A·s' + A²)/(s'² + k·s' + 1); DC = A², HF = 1.
            const double gs = g / std::sqrt (A);
            const double k = 1.0 / q;
            addSecondOrder (d, gs, q, 1.0, k * (A - 1.0), A * A - 1.0);
            break;
        }
        case FilterType::HighShelf:
        {
            const double gs = g * std::sqrt (A);
            const double k = 1.0 / q;
            addSecondOrder (d, gs, q, A * A, k * (1.0 - A) * A, 1.0 - A * A);
            break;
        }
        case FilterType::LowCut:
            designCut (d, g, slopeToOrder (std::clamp (p.slope, 0, kSlopeCount - 1)), q, true);
            break;
        case FilterType::HighCut:
            designCut (d, g, slopeToOrder (std::clamp (p.slope, 0, kSlopeCount - 1)), q, false);
            break;
        case FilterType::Notch:
        {
            const double k = 1.0 / q;
            addSecondOrder (d, g, q, 1.0, -k, 0.0);
            break;
        }
        case FilterType::BandPass:
        {
            // H = (s/Q)/(s² + s/Q + 1): ganancia exacta 1 (0 dB) en fc, nunca por encima.
            const double k = 1.0 / q;
            addSecondOrder (d, g, q, 0.0, k, 0.0);
            break;
        }
        case FilterType::Count:
        default:
            break;
    }
}

} // namespace prism
