// PRISM Q — Seguimiento de frecuencia fundamental (YIN, de Cheveigné & Kawahara 2002).
#pragma once

#include <vector>

namespace prism::analysis
{
struct PitchFrame
{
    double timeSec = 0.0;
    double f0 = 0.0;          // 0 si no hay periodicidad fiable
    double aperiodicity = 1.0; // valor mínimo de la CMNDF (0 = perfectamente periódico)
};

struct PitchSummary
{
    std::vector<PitchFrame> frames;
    double voicedRatio = 0.0;   // fracción de frames activos con f0 fiable
    double medianF0 = 0.0;
    double f0Low = 0.0, f0High = 0.0; // percentiles 10 y 90
    double meanAperiodicity = 1.0;
};

/** x: audio mono a 16 kHz. Rango 40–1000 Hz. */
PitchSummary trackPitch (const std::vector<float>& x16k);

} // namespace prism::analysis
