// PRISM Q — Decisión estática/dinámica de las bandas propuestas (Fase 6, v1).
//
// HEURÍSTICA VERIFICADA, no un modelo entrenado (ver docs/DSP_SPEC.md §Automatización):
//  1. Durante el análisis se mide, con el MISMO detector del EQ dinámico (pasa-banda SVF + pico de dos etapas),
//     la distribución temporal del nivel en bandas de 1/3 de octava (perfil de nivel, p50/p90/p99).
//  2. Una banda de atenuación propuesta se vuelve dinámica solo si el problema que corrige puede ser
//     intermitente (sibilancia, dureza, resonancia poco persistente, graves) Y su región varía ≥ 6 dB entre los
//     momentos normales (p50) y los fuertes (p90). Así actúa solo cuando el problema aparece y deja intacto el resto.
//  3. Si no hay perfil (proyecto anterior a la Fase 6) o el problema es constante, la banda sigue siendo estática.
#pragma once

#include <string>
#include <vector>

#include "core/Types.h"

namespace prism::analysis
{
struct Finding;
struct Resonance;

/** Distribución temporal del nivel por bandas de 1/3 de octava (dBFS de pico del detector). */
struct LevelProfile
{
    std::vector<float> freqs, p50, p90, p99;
    float broadP50 = 0, broadP90 = 0; // nivel de banda ancha (pico por fotograma de 10 ms), misma estadística
    bool hasBroad = false;
    bool valid() const noexcept { return hasBroad && ! freqs.empty() && p50.size() == freqs.size() && p90.size() == freqs.size(); }
};

/** Q del pasa-banda con el que se mide el perfil (1/3 de octava). */
constexpr double kProfileQ = 4.318;

/** Calcula el perfil a partir del audio analizado (hilo de fondo). right puede estar vacío. */
LevelProfile computeLevelProfile (const std::vector<float>& left, const std::vector<float>& right, double sampleRate);

struct DynamicsAdvice
{
    int bandIndex = -1;
    std::string reason; // explicación en español, con las medidas
};

/**
 * Revisa las bandas de una propuesta y vuelve dinámicas las que corrigen un problema intermitente.
 * Devuelve qué bandas cambió y por qué. No toca bandas de corte, de realce ni las que no tienen hallazgo asociado.
 */
std::vector<DynamicsAdvice> adviseDynamics (BandArray& bands, int numBands, const LevelProfile& profile,
                                            const std::vector<Finding>& findings, const std::vector<Resonance>& resonances);

} // namespace prism::analysis
