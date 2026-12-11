// PRISM Q — tipos básicos del motor de ecualización (sin dependencias de JUCE).
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace prism
{
constexpr int kMaxBands = 24;
constexpr int kMaxChannels = 2;

/** Tipos de filtro. LowCut = pasa-altos, HighCut = pasa-bajos. */
enum class FilterType : int
{
    Bell = 0,
    LowShelf,
    HighShelf,
    LowCut,
    HighCut,
    Notch,
    BandPass, // ganancia unidad en fc, 12 dB/oct a cada lado (añadido en la Fase 4; al final para no cambiar índices guardados)
    Count
};

/** Dónde actúa cada banda. */
enum class Placement : int
{
    Stereo = 0,
    Left,
    Right,
    Mid,
    Side,
    Count
};

/** Pendientes disponibles para LowCut/HighCut (dB/oct) y su orden de filtro. */
constexpr std::array<int, 8> kSlopeDbPerOct { 6, 12, 18, 24, 36, 48, 72, 96 };
constexpr int kSlopeCount = (int) kSlopeDbPerOct.size();
constexpr int slopeToOrder (int slopeIndex) noexcept { return kSlopeDbPerOct[(size_t) slopeIndex] / 6; }

/** Máximo de secciones de 2º orden por banda (96 dB/oct = orden 16 = 8 secciones). */
constexpr int kMaxSections = 8;

constexpr double kMinFreq = 10.0;
constexpr double kMaxFreq = 30000.0;
constexpr double kMinQ = 0.025;
constexpr double kMaxQ = 40.0;
constexpr double kMaxGainDb = 30.0;

struct BandParams
{
    bool enabled = false;
    FilterType type = FilterType::Bell;
    double freqHz = 1000.0;
    double gainDb = 0.0;
    double q = 0.7071067811865476;
    int slope = 1; // índice en kSlopeDbPerOct
    Placement placement = Placement::Stereo;

    // EQ dinámico (Fase 6; ver docs/DSP_SPEC.md). Solo tiene efecto en Bell y shelves y en fase mínima.
    bool dynamic = false;
    double dynThresholdDb = -24.0; // nivel del detector (dBFS de pico de la señal filtrada)
    double dynRangeDb = -6.0;      // variación máxima: < 0 atenúa al superar el umbral, > 0 realza
    double dynRatio = 4.0;
    double dynAttackMs = 10.0;
    double dynReleaseMs = 150.0;

    /** Parámetros que cambian la estructura del filtro (requieren crossfade, no suavizado). */
    bool sameStructure (const BandParams& o) const noexcept
    {
        return type == o.type && slope == o.slope && placement == o.placement;
    }
};

using BandArray = std::array<BandParams, kMaxBands>;

/** true si el tipo usa ganancia (y por tanto se ve afectado por la intensidad global). */
constexpr bool typeHasGain (FilterType t) noexcept
{
    return t == FilterType::Bell || t == FilterType::LowShelf || t == FilterType::HighShelf;
}

/** true si la banda admite dinámica (Fase 6). */
constexpr bool typeSupportsDynamics (FilterType t) noexcept { return typeHasGain (t); }

constexpr double kMinDynThresholdDb = -60.0, kMaxDynThresholdDb = 0.0;
constexpr double kMaxDynRangeDb = 24.0;
constexpr double kMinDynRatio = 1.5, kMaxDynRatio = 20.0;
constexpr double kMinDynAttackMs = 1.0, kMaxDynAttackMs = 200.0;
constexpr double kMinDynReleaseMs = 10.0, kMaxDynReleaseMs = 2000.0;

/**
 * Ganancia efectiva de una banda con la intensidad global (scale = 1 → 100 %).
 * Hasta el 100 % es proporcional (0 % = original, 50 % = corrección sutil). Por encima, cada dB extra
 * crece menos cuanto mayor es la ganancia: una campana de 2 dB llega a 2,75 dB al 150 %, una de 9 dB
 * solo a 10,8 dB. Así subir la intensidad acentúa el carácter sin exagerar los extremos.
 */
inline double effectiveGainDb (double gainDb, double scale) noexcept
{
    if (scale <= 1.0)
        return gainDb * scale;
    const double a = gainDb < 0 ? -gainDb : gainDb;
    return gainDb * (1.0 + (scale - 1.0) / (1.0 + a / 6.0));
}

} // namespace prism
