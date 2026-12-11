// PRISM Q — CandidateGenerator (Fase 3): tres curvas de ecualización independientes a partir del análisis.
//
// Cada propuesta resuelve su PROPIO problema de optimización (EqOptimizer) con objetivos, límites y
// pesos distintos; no son versiones escaladas de una misma curva:
//   A (natural)    corrige solo lo claro, con poca ganancia, pocos filtros y alto peso al daño tímbrico;
//   B (equilibrio) corrige los problemas detectados y equilibra las zonas que sobresalen de la forma
//                  propia del espectro, sin aplanarlo;
//   C (carácter)   corrige y además aplica una intención tonal propia de cada familia de instrumento.
// Los objetivos tonales por familia son REGLAS escritas a mano (documentadas en CandidateGenerator.cpp),
// no un modelo entrenado. Las puntuaciones son medidas sobre el espectro analizado y la curva propuesta.
#pragma once

#include <array>
#include <string>
#include <vector>

#include "AnalysisEngine.h"
#include "core/Types.h"

namespace prism::analysis
{
struct SuggestInput
{
    double sampleRate = 48000.0;
    Instrument instrument = Instrument::Unknown;
    bool stereo = false;
    std::vector<double> freqs;   // espectro de largo plazo (ascendente)
    std::vector<double> levelDb; // dB por banda de ancho logarítmico constante
    std::vector<Finding> findings;
    double percussiveRatio = 0.0;
    double medianF0 = 0.0;
    double confidence = 1.0; // confianza de la clasificación (1 = corregida a mano)
    // Fase 4: bandas bloqueadas por el usuario. Se respetan: el optimizador cuenta con su respuesta, no
    // corrige en la zona donde actúan (no las contrarresta) y las propuestas usan solo las bandas libres.
    std::vector<BandParams> lockedBands;
    int maxBands = kMaxBands; // bandas libres disponibles para las propuestas
    // Fase 5 (activos por defecto; se pueden desactivar para medir su efecto en el banco de pruebas)
    // Ponderación ERB + enmascaramiento: evaluada en el banco de pruebas sin beneficio medible frente a la
    // ponderación por nivel, así que está desactivada por defecto (D41). Se conserva para nuevas evaluaciones.
    bool perceptualWeighting = false;
    bool responsiveIntentions = true;  // las intenciones se adaptan a lo que ya tiene la grabación
    // Fase 6: decisión estática/dinámica (vacío = proyecto anterior: todas las bandas estáticas)
    LevelProfile levelProfile;
    std::vector<Resonance> resonances;
    bool dynamicBands = true;
};

struct CandidateScores // 0..1, mayor es mejor
{
    double clarity = 0;      // relación presencia (2–5 kHz) / medios graves (200–500 Hz) respecto al original
    double naturalness = 0;  // poca corrección donde está la energía, curva simple
    double balance = 0;      // zonas que sobresalen de la forma propia del espectro, tras la curva
    double transients = 0;   // proxy espectral: no restar ataque frente a cuerpo en material percusivo
};

struct Candidate
{
    std::string key;         // "A", "B", "C"
    std::string name;        // adaptado al instrumento
    std::string tagline;     // intención en una frase
    std::string description; // qué hace la curva (generado a partir de las bandas)
    std::vector<std::string> reasons; // por qué (Fase 5): hallazgos que corrige, intención aplicada y lo que conserva
    BandArray bands {};
    int numBands = 0;
    CandidateScores scores;
    double loudnessChangeDb = 0; // cambio de sonoridad estimado sobre el espectro analizado (intensidad 100 %)
    double fitRmsDb = 0;
    std::vector<double> curveDb; // respuesta (Mid) sobre 'freqs' del conjunto
};

struct CandidateSet
{
    bool valid = false;
    std::vector<double> freqs; // malla de visualización (1/12 oct)
    std::array<Candidate, 3> candidates;
    double minDistanceDb = 0;  // menor distancia RMS ponderada entre dos propuestas
    double processingSec = 0;
    bool conservative = false; // confianza baja en la clasificación: intenciones genéricas y atenuadas
};

CandidateSet generateCandidates (const SuggestInput& input);

/** Entrada a partir de un análisis completo (espectro de 1/3 oct en la malla de 1/24 oct). */
SuggestInput suggestInputFrom (const AnalysisResult& result, Instrument instrument);

/** Cambio de sonoridad (dB) que produce 'bands' sobre el espectro analizado, ponderación K (BS.1770). */
double estimateLoudnessChangeDb (const SuggestInput& input, const BandArray& bands, double intensity);

/** Distancia RMS (dB) entre dos curvas, ponderada por dónde la señal tiene energía. */
double curveDistanceDb (const SuggestInput& input, const std::vector<double>& freqs,
                        const std::vector<double>& a, const std::vector<double>& b);

} // namespace prism::analysis
