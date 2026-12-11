// PRISM Q — Motor de análisis (Fase 2): orquesta todos los módulos sobre un fragmento grabado.
// Se ejecuta en un hilo de fondo; nunca en el hilo de audio.
#pragma once

#include <string>
#include <vector>

#include "InstrumentClassifier.h"
#include "Loudness.h"
#include "PitchTracker.h"
#include "ResonanceDetector.h"
#include "SpectralAnalysis.h"
#include "VggTagger.h"
#include "DynamicsAdvisor.h"

namespace prism::analysis
{
enum class FindingType
{
    Resonance, Sibilance, BassBuildup, LowMidExcess, Harshness, LackOfClarity, LackOfAir,
    Noise, Clipping, OverCompressed, PhaseIssue, NarrowStereo,
    Nasal, Brightness // Fase 5 (al final: los proyectos guardan el índice)
};

struct Finding
{
    FindingType type;
    double severity = 0;     // 0..1
    double freqLo = 0, freqHi = 0; // Hz (0 si no aplica)
    double valueDb = 0;      // magnitud medida asociada
    std::string text;        // descripción en español
};

struct AnalysisResult
{
    bool valid = false;
    std::string error;
    double sampleRate = 0;
    double durationSec = 0;
    double processingSec = 0;
    int taggerPatches = 0;

    Classification classification;
    PitchSummary pitch;
    LoudnessResult loudness;
    SpectralProfile spectrum;
    ResonanceReport resonances;
    std::vector<Finding> findings; // ordenados por severidad
    LevelProfile levelProfile;     // Fase 6: distribución temporal del nivel por 1/3 oct (decisión estática/dinámica)
};

/** Analiza audio (L y opcionalmente R) a sampleRate. tagger debe estar cargado (si no, solo descriptores). */
AnalysisResult analyze (const std::vector<float>& left, const std::vector<float>& right, double sampleRate,
                        const VggTagger& tagger);

/** Recalcula los hallazgos para un instrumento dado (p. ej. tras una corrección manual). */
std::vector<Finding> detectFindings (const AnalysisResult& r, Instrument instrument);

} // namespace prism::analysis
