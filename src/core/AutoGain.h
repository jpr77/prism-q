// PRISM Q — LoudnessMatcher (Fase 1): compensación estimada a partir de la curva.
//
// Estima el cambio de sonoridad que produciría la curva sobre ruido rosa, con la ponderación K
// de ITU-R BS.1770 (prefiltro + RLB). Es una estimación determinista (sin bombeo), no una medida
// de la señal real; la Fase 4 añadirá compensación basada en la sonoridad medida.
// Estéreo: se asume 80 % de la energía en Mid y 20 % en Side (documentado en DECISIONS.md).
#pragma once

#include "CurveModel.h"

namespace prism
{
/** Ganancia de compensación en dB (negativa si la curva sube la sonoridad). */
double estimateAutoGainDb (const CurveModel& curve, int numChannels);

/** Magnitud de la ponderación K (BS.1770) en una frecuencia (Hz). */
double kWeightingMagnitude (double freqHz);

} // namespace prism
