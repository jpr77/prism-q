// PRISM Q — Diseño de FIR de fase lineal a partir de la respuesta exacta de la curva.
// Se ejecuta en un hilo de fondo; nunca en el hilo de audio.
#pragma once

#include <functional>
#include <vector>

#include "CurveModel.h"

namespace prism
{
/** Longitud (impar) del FIR para una frecuencia de muestreo: ~170 ms de ventana. */
int linearPhaseLength (double sampleRate) noexcept;

/**
 * FIR simétrico (fase cero retrasada) cuya respuesta aproxima `response(f)` (real, con signo).
 * Muestreo en frecuencia sobre malla 4x y ventana de Tukey (alfa 0.5).
 * @param length impar. La latencia resultante es (length-1)/2.
 */
void designZeroPhaseFir (const std::function<double (double)>& response, double sampleRate,
                         int length, std::vector<double>& out);

/**
 * Conjunto de FIR para estéreo con bandas L/R y M/S combinadas en una sola etapa:
 *   outL = hLL * inL + hRL * inR,   outR = hLR * inL + hRR * inR
 * Para mono solo se usa hLL.
 */
struct LinearPhaseSet
{
    int length = 0;
    int latency = 0;
    bool needsCross = false;
    std::vector<double> hLL, hRR, hLR, hRL;
};

void designLinearPhaseSet (const CurveModel& curve, int numChannels, int length, LinearPhaseSet& out);

} // namespace prism
