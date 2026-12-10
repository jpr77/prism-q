// PRISM Q — PsychoacousticEngine (parte 1): sonoridad ITU-R BS.1770-4 / EBU R128.
#pragma once

#include <vector>

namespace prism::analysis
{
struct LoudnessResult
{
    double integratedLufs = -144.0; // BS.1770-4 con compuertas absoluta (-70) y relativa (-10 LU)
    double loudnessRange = 0.0;     // LRA, EBU Tech 3342 (LU)
    double maxShortTermLufs = -144.0;
    double maxMomentaryLufs = -144.0;
    std::vector<float> shortTermLufs; // un valor cada 100 ms (ventana de 3 s)
};

/** Calcula la sonoridad de 1 o 2 canales (los canales vacíos se ignoran). */
LoudnessResult measureLoudness (const std::vector<float>& left, const std::vector<float>& right, double sampleRate);

/** Aplica la ponderación K (prefiltro + RLB) diseñada para cualquier frecuencia de muestreo. */
std::vector<double> kWeight (const std::vector<float>& x, double sampleRate);

} // namespace prism::analysis
