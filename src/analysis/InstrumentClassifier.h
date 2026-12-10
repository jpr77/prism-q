// PRISM Q — InstrumentClassifier: fusión de un modelo preentrenado y descriptores acústicos.
//
// TRANSPARENCIA: la parte de IA es musicnn MTT_vgg (50 etiquetas de MagnaTagATune). Ese modelo no
// conoce piezas individuales de batería, bajo eléctrico, 808 ni pads; esas clases se deciden con reglas
// sobre descriptores medidos (percusividad HPSS, reparto de energía, f0, ataques, caídas). Los pesos de
// la fusión están en InstrumentClassifier.cpp, documentados, y son heurísticos (no entrenados).
#pragma once

#include <array>
#include <string>
#include <vector>

#include "Loudness.h"
#include "PitchTracker.h"
#include "SpectralAnalysis.h"

namespace prism::analysis
{
enum class Instrument : int
{
    MaleVocal = 0, FemaleVocal, Choir, AcousticGuitar, ElectricGuitar, ElectricBass, SubBass808,
    Piano, Keys, Synth, Pad, Kick, Snare, HiHat, Toms, DrumKit, Percussion, Strings, Winds, FullMix,
    Unknown, Count
};
constexpr int kNumInstruments = (int) Instrument::Count;

/** Nombre para la interfaz (español). */
const char* instrumentName (Instrument i);
/** Identificador estable para guardar en el estado. */
const char* instrumentKey (Instrument i);
Instrument instrumentFromKey (const std::string& key);

/** Familia, usada para reglas de detección de problemas y (Fase 3) objetivos de ecualización. */
enum class Family { Vocal, Guitar, Bass, Keys, Synth, Drums, Orchestral, Mix, Unknown };
Family familyOf (Instrument i);

struct Classification
{
    Instrument best = Instrument::Unknown;
    double confidence = 0;                         // probabilidad calibrada de la clase elegida
    double bestScore = 0;                          // puntuación cruda de la mejor clase (fuerza de la evidencia)
    double modelStrength = 0;                      // etiqueta dominante del modelo (0..1)
    std::array<double, kNumInstruments> probs {};  // softmax de las puntuaciones (Unknown = 0 salvo baja confianza)
    std::vector<std::pair<std::string, float>> topTags; // etiquetas del modelo, ordenadas
};

Classification classify (const std::array<float, 50>& tags, const std::vector<std::string>& tagNames,
                         const SpectralProfile& sp, const PitchSummary& pitch);

} // namespace prism::analysis
