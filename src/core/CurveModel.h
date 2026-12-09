// PRISM Q — Modelo de la curva: respuesta exacta de cada banda y de la cadena completa.
// Usado por la UI, el auto gain y el diseño del FIR de fase lineal. No usar en el hilo de audio.
#pragma once

#include <array>

#include "Svf.h"

namespace prism
{
/** Magnitudes por dominio (multiplicativas). */
struct DomainMagnitudes
{
    double left = 1.0;  // bandas Stereo + Left
    double right = 1.0; // bandas Stereo + Right
    double mid = 1.0;   // bandas Mid
    double side = 1.0;  // bandas Side
    double mono = 1.0;  // con entrada mono: Stereo + Left + Right + Mid
};

class CurveModel
{
public:
    void set (const BandArray& bands, double intensity, double sampleRate);

    bool isEnabled (int band) const noexcept { return params[(size_t) band].enabled; }
    double bandMagnitude (int band, double freqHz) const noexcept;
    DomainMagnitudes domains (double freqHz) const noexcept;
    /** Producto de todas las bandas activas (vista combinada para la UI). */
    double totalMagnitude (double freqHz) const noexcept;
    double getSampleRate() const noexcept { return fs; }
    bool anyEnabled() const noexcept;

private:
    double fs = 48000.0;
    BandArray params {};
    std::array<BandDesign, kMaxBands> designs {};
};

} // namespace prism
