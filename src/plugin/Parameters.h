// PRISM Q — StateManager: definición de parámetros, lectura rápida desde el hilo de audio.
#pragma once

#include <array>
#include <juce_audio_processors/juce_audio_processors.h>

#include "core/Types.h"

namespace prism::params
{
constexpr int kStateVersion = 3; // 2 = Fase 4 (active, Band Pass, bloqueos, personalización); 3 = Fase 6 (EQ dinámico)

enum class PhaseMode : int { Minimum = 0, Linear = 1 };

juce::String bandId (int band, const char* field);

inline const char* const kOutGain = "out_gain";
inline const char* const kAutoGain = "auto_gain";
inline const char* const kPhaseMode = "phase_mode";
inline const char* const kIntensity = "intensity";
inline const char* const kOriginal = "original";

juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

juce::StringArray filterTypeNames();
juce::StringArray slopeNames();
juce::StringArray placementNames();

/** Punteros a los valores atómicos de los parámetros (lectura sin bloqueo en el hilo de audio). */
struct Snapshotter
{
    struct BandPtrs
    {
        std::atomic<float>* on = nullptr;
        std::atomic<float>* type = nullptr;
        std::atomic<float>* freq = nullptr;
        std::atomic<float>* gain = nullptr;
        std::atomic<float>* q = nullptr;
        std::atomic<float>* slope = nullptr;
        std::atomic<float>* place = nullptr;
        std::atomic<float>* active = nullptr;
        std::atomic<float>* dyn = nullptr;
        std::atomic<float>* thr = nullptr;
        std::atomic<float>* range = nullptr;
        std::atomic<float>* ratio = nullptr;
        std::atomic<float>* att = nullptr;
        std::atomic<float>* rel = nullptr;
    };

    explicit Snapshotter (juce::AudioProcessorValueTreeState& state);

    void readBands (BandArray& out) const noexcept;
    /** Frecuencia y Q de escucha aislada de una banda (los shelves y cortes se escuchan en torno a su esquina). */
    void readAudition (int band, float& freqHz, float& q) const noexcept;
    float outGainDb() const noexcept { return outGain->load(); }
    bool autoGain() const noexcept { return autoGainOn->load() > 0.5f; }
    PhaseMode phaseMode() const noexcept { return phase->load() > 0.5f ? PhaseMode::Linear : PhaseMode::Minimum; }
    double intensity() const noexcept { return (double) intensityPct->load() / 100.0; }
    bool original() const noexcept { return originalOn->load() > 0.5f; }

private:
    std::array<BandPtrs, kMaxBands> bands;
    std::atomic<float>* outGain = nullptr;
    std::atomic<float>* autoGainOn = nullptr;
    std::atomic<float>* phase = nullptr;
    std::atomic<float>* intensityPct = nullptr;
    std::atomic<float>* originalOn = nullptr;
};

/** Frecuencia por defecto de cada banda (distribución logarítmica). */
float defaultBandFreq (int band);

} // namespace prism::params
