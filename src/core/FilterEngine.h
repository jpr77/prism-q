// PRISM Q — Motor IIR de fase mínima: 24 bandas en serie, double, sin asignaciones.
#pragma once

#include <array>
#include <cstdint>

#include "EqBand.h"

namespace prism
{
class FilterEngine
{
public:
    void prepare (double sampleRate) noexcept;
    void reset() noexcept;

    /** Actualiza los objetivos de todas las bandas. Apto para el hilo de audio. */
    void setBands (const BandArray& bands, double intensity) noexcept;

    /** Procesa in situ. numCh = 1 o 2. Resultado independiente del tamaño de bloque. */
    void process (double* const* ch, int numCh, int numSamples) noexcept;

    bool anyBandActive() const noexcept;
    const EqBand& getBand (int i) const noexcept { return bands[(size_t) i]; }
    double getSampleRate() const noexcept { return fs; }

private:
    double fs = 48000.0;
    std::uint64_t sampleCounter = 0;
    std::array<EqBand, kMaxBands> bands;
};

} // namespace prism
