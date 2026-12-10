// PRISM Q — AudioEngine: orquesta IIR (fase mínima) / FIR (fase lineal), Original, ganancia de salida,
// auto gain, transiciones de modo y medidores. Todo lo que ocurre aquí es apto para tiempo real.
#pragma once

#include <atomic>
#include <juce_dsp/juce_dsp.h>

#include "DesignWorker.h"
#include "core/FilterEngine.h"

namespace prism
{
class SpectrumAnalyzer;

struct EngineControls
{
    BandArray bands {};
    double intensity = 1.0;
    params::PhaseMode mode = params::PhaseMode::Minimum;
    float outGainDb = 0.0f;
    bool autoGain = false;
    float autoGainDb = 0.0f;
    bool original = false;
    bool compare = false;        // comparación A/B/C/Original: ganancia = compensación de sonoridad
    float compareGainDb = 0.0f;
};

class AudioEngine
{
public:
    explicit AudioEngine (IrHandoff& handoff);

    /** No es tiempo real: reserva toda la memoria. */
    void prepare (double sampleRate, int maxBlockSize, int numChannels, params::PhaseMode initialMode);
    void reset();

    /** Hilo de audio. Devuelve true si la latencia cambió (el procesador lo notifica al host). */
    bool process (juce::AudioBuffer<float>& buffer, const EngineControls& controls, SpectrumAnalyzer* analyzer) noexcept;

    int latencyFor (params::PhaseMode m) const noexcept { return m == params::PhaseMode::Linear ? linearLatency : 0; }
    params::PhaseMode currentMode() const noexcept { return activeMode; }

    // Medidores (pico, lectura desde la UI)
    std::atomic<float> inPeak[2] {}, outPeak[2] {};

private:
    void processChunk (float* const* io, int numCh, int n, const EngineControls& c, SpectrumAnalyzer* analyzer) noexcept;
    void pickUpNewIr() noexcept;

    IrHandoff& handoff;
    FilterEngine iir;
    juce::dsp::Convolution convDirect { juce::dsp::Convolution::NonUniform { 256 } };
    juce::dsp::Convolution convCross { juce::dsp::Convolution::NonUniform { 256 } };

    double fs = 48000.0;
    int maxBlock = 512;
    int channels = 2;
    int linearLatency = 0;
    bool irLoaded = false;
    bool crossNeeded = false;
    int crossHoldSamples = 0;

    params::PhaseMode activeMode = params::PhaseMode::Minimum;
    double modeGain = 1.0, modeFadeStep = 0.0;

    // Suavizados
    double outGainLin = 1.0, gainAlpha = 0.0;
    double originalMix = 0.0, originalStep = 0.0;

    // Buffers preasignados
    juce::HeapBlock<double> wetD[2], dryD[2];
    juce::AudioBuffer<float> convIn, convOut, crossIn, crossOut;
    juce::HeapBlock<double> delayBuf[2];
    int delayWrite = 0;
    juce::HeapBlock<float> monoScratch;
};

} // namespace prism
