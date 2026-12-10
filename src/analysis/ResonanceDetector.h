// PRISM Q — ResonanceDetector: picos estrechos y persistentes que NO son armónicos musicales.
//
// Criterios:
//  1) Prominencia en el espectro de fondo (percentil 20 por celda de 1/48 oct): ≥ 4 dB sobre la mediana
//     en 1/3 oct. Los parciales de las notas aparecen y desaparecen; una resonancia fija colorea todo.
//  2) Persistencia: la celda sobresale ≥ 3 dB de su entorno en ≥ 50 % de los frames activos.
//  3) No armónico: en la mayoría de los frames con pitch no coincide con k·f0 de la nota que suena (YIN),
//     ni forma parte de una serie armónica de picos persistentes (nota o acorde sostenido = timbre).
#pragma once

#include <vector>

#include "PitchTracker.h"

namespace prism::analysis
{
struct Resonance
{
    double freqHz = 0;
    double prominenceDb = 0; // exceso medio sobre la envolvente local
    double q = 4;            // estimado a partir del ancho a mitad de prominencia
    double persistence = 0;  // fracción de frames activos
    double harmonicFraction = 0;
    double freeFramePresence = -1; // fracción de frames sin armónico cercano en los que sobresale (-1 = sin datos)
    double severity = 0;     // prominencia × persistencia
};

struct ResonanceReport
{
    std::vector<Resonance> resonances;       // ordenadas por severidad (máx. 8)
    std::vector<Resonance> harmonicPeaks;     // picos persistentes descartados por ser armónicos (diagnóstico)
};

ResonanceReport detectResonances (const std::vector<float>& mono, double sampleRate, const PitchSummary& pitch);

} // namespace prism::analysis
