// PRISM Q — EQOptimizer (Fase 3): ajusta un conjunto pequeño de bandas a una curva objetivo.
//
// Optimización multiobjetivo por suma ponderada de costes (todos en dB²):
//   · error de ajuste ponderado por la importancia perceptiva de cada frecuencia (energía de la señal),
//   · penalización de ganancias extremas (por encima de una ganancia "blanda"),
//   · coste fijo por cada filtro (menos filtros = curva más simple),
//   · complejidad de la curva (segunda diferencia en el eje log-frecuencia),
//   · daño tímbrico: magnitud de la corrección donde la señal concentra su energía.
// Búsqueda: inserción voraz de bandas en el mayor residuo ponderado, optimización local de cada banda
// (frecuencia, ganancia y Q en dominios logarítmicos) con Nelder–Mead sobre la respuesta EXACTA del
// filtro (designBand), refinamiento conjunto por coordenadas y poda de bandas que no aportan.
// No es aprendizaje automático: es optimización numérica determinista.
#pragma once

#include <vector>

#include "core/Types.h"

namespace prism::analysis
{
struct FitProblem
{
    double sampleRate = 48000.0;
    std::vector<double> freqs;        // malla logarítmica ascendente
    std::vector<double> targetDb;     // curva objetivo
    std::vector<double> fitWeight;    // importancia del error (>0)
    std::vector<double> timbreWeight; // dónde la señal concentra energía (0..1), para el daño tímbrico
    std::vector<double> fixedDb;      // respuesta de bandas fijas ya decididas (p. ej. pasa-altos); puede estar vacío
    std::vector<double> boostCeilingDb; // realce máximo admitido por frecuencia (penalización fuerte); puede estar vacío
    std::vector<double> userDb;         // parte de fixedDb que decidió el usuario (bandas bloqueadas): no se
                                        // penaliza como daño tímbrico, realce ni complejidad; puede estar vacío
};

struct OptimizerSettings
{
    int maxBands = 6;
    double maxBoostDb = 4.0;
    double maxCutDb = 9.0;
    double softGainDb = 4.0;       // a partir de aquí cada dB se penaliza
    double lambdaGain = 0.02;      // por dB² por encima de softGainDb
    double lambdaBand = 0.04;      // dB² por cada filtro
    double lambdaComplexity = 0.05;
    double lambdaTimbre = 0.0;     // por dB² de corrección media en la zona de energía
    double minQ = 0.4, maxQ = 12.0;
    bool allowShelves = true;
    bool allowLowShelfBoost = true; // false: un shelf grave solo puede recortar
};

struct FitReport
{
    double cost = 0;          // coste total
    double fitRmsDb = 0;      // error RMS ponderado
    double complexity = 0;    // media |segunda diferencia| (dB)
    double timbreDb = 0;      // corrección RMS ponderada por energía
    int evaluations = 0;
};

/** Ajusta bandas (colocación Stereo, intensidad 100 %). Devuelve solo las bandas útiles. */
std::vector<BandParams> fitBands (const FitProblem& problem, const OptimizerSettings& settings, FitReport* report = nullptr);

/** Respuesta en dB de un conjunto de bandas (solo magnitud Stereo/Mid) sobre una malla. */
std::vector<double> responseDb (const std::vector<BandParams>& bands, const std::vector<double>& freqs,
                                double sampleRate, double intensity = 1.0);

/** Respuesta en dB de una sola banda. */
void addBandResponseDb (const BandParams& band, const std::vector<double>& freqs, double sampleRate,
                        double intensity, std::vector<double>& accum);

} // namespace prism::analysis
