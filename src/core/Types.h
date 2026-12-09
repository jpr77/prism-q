// PRISM Q — tipos básicos del motor de ecualización (sin dependencias de JUCE).
#pragma once

#include <array>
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

} // namespace prism
