// PRISM Q — Filtro de variables de estado (SVF) trapezoidal, en double.
//
// Topología de Andrew Simper (Cytomic, "Linear Trapezoidal Integrated SVF", 2013).
// Ventajas frente a biquads en forma directa: estable bajo modulación de coeficientes,
// bajo ruido de redondeo en graves y respuesta igual a la del prototipo analógico
// transformado por bilineal con pre-warping, lo que permite calcularla exactamente.
#pragma once

#include <complex>

#include "Types.h"

namespace prism
{
/** Coeficientes de una sección. order = 2 (SVF) u order = 1 (integrador TPT de un polo). */
struct SectionCoeffs
{
    int order = 2;
    double g = 0.0;  // tan(pi * fc / fs), posiblemente escalado (shelves)
    double k = 1.4142135623730951; // 1/Q
    // Mezcla de salidas: y = m0*v0 + m1*v1(BP) + m2*v2(LP). Para orden 1: y = m0*x + m2*LP.
    double m0 = 1.0, m1 = 0.0, m2 = 0.0;
    // Derivados para el procesamiento
    double a1 = 0.0, a2 = 0.0, a3 = 0.0; // orden 2
    double G = 0.0;                      // orden 1: g/(1+g)

    void finalise() noexcept
    {
        if (order == 2)
        {
            a1 = 1.0 / (1.0 + g * (g + k));
            a2 = g * a1;
            a3 = g * a2;
        }
        else
        {
            G = g / (1.0 + g);
        }
    }

    /** Respuesta en frecuencia exacta en w = 2*pi*f/fs. */
    std::complex<double> response (double w) const noexcept
    {
        const std::complex<double> s (0.0, std::tan (0.5 * w) / g); // s normalizada
        if (order == 2)
        {
            const auto d = s * s + k * s + 1.0;
            return m0 + (m1 * s + m2) / d;
        }
        // orden 1: LP = 1/(1+s), y = m0*x + m2*LP
        return m0 + m2 / (1.0 + s);
    }
};

/** Estado de una sección (un canal). */
struct SectionState
{
    double ic1 = 0.0, ic2 = 0.0;
    void reset() noexcept { ic1 = ic2 = 0.0; }
};

inline double processSection (const SectionCoeffs& c, SectionState& st, double v0) noexcept
{
    if (c.order == 2)
    {
        const double v3 = v0 - st.ic2;
        const double v1 = c.a1 * st.ic1 + c.a2 * v3;
        const double v2 = st.ic2 + c.a2 * st.ic1 + c.a3 * v3;
        st.ic1 = 2.0 * v1 - st.ic1;
        st.ic2 = 2.0 * v2 - st.ic2;
        return c.m0 * v0 + c.m1 * v1 + c.m2 * v2;
    }
    // Un polo TPT (Zavalishin): v = (x - s) * G; lp = v + s; s = lp + v
    const double v = (v0 - st.ic1) * c.G;
    const double lp = v + st.ic1;
    st.ic1 = lp + v;
    return c.m0 * v0 + c.m2 * lp;
}

/** Diseño completo de una banda: hasta kMaxSections secciones en cascada. */
struct BandDesign
{
    int numSections = 0;
    SectionCoeffs sections[kMaxSections];

    std::complex<double> response (double w) const noexcept
    {
        std::complex<double> h (1.0, 0.0);
        for (int i = 0; i < numSections; ++i)
            h *= sections[i].response (w);
        return h;
    }
};

/**
 * Calcula los coeficientes de una banda.
 * @param gainScale  factor de intensidad global aplicado a la ganancia (1.0 = 100 %).
 * No asigna memoria: apto para el hilo de audio.
 */
void designBand (const BandParams& p, double gainScale, double sampleRate, BandDesign& out) noexcept;

} // namespace prism
