// PRISM Q — PluginProcessor: integración con el host.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "AnalysisController.h"
#include "AnalysisRecorder.h"
#include "AudioEngine.h"
#include "CompareSlots.h"
#include "DesignWorker.h"
#include "Parameters.h"
#include "ProposalController.h"
#include "SpectrumAnalyzer.h"

class PrismQAudioProcessor final : public juce::AudioProcessor,
                                   private juce::AudioProcessorValueTreeState::Listener,
                                   private juce::AsyncUpdater
{
public:
    PrismQAudioProcessor();
    ~PrismQAudioProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;
    using AudioProcessor::processBlockBypassed;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "PRISM Q"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.5; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // --- Acceso para la UI y las pruebas
    juce::AudioProcessorValueTreeState& getState() noexcept { return state; }
    juce::UndoManager& getUndoManager() noexcept { return undo; }
    prism::SpectrumAnalyzer& getAnalyzer() noexcept { return analyzer; }
    prism::AudioEngine& getEngine() noexcept { return engine; }
    prism::DesignWorker& getDesignWorker() noexcept { return worker; }
    float getAutoGainDb() const noexcept { return worker.getAutoGainDb(); }
    prism::AnalysisController& getAnalysis() noexcept { return analysis; }
    prism::AnalysisRecorder& getRecorder() noexcept { return recorder; }
    prism::ProposalController& getProposals() noexcept { return proposals; }
    prism::CompareSlots& getCompare() noexcept { return compare; }
    /** Escucha aislada (Band Solo): banda 0..23, o -1 para desactivar. Cualquier hilo. */
    void setAuditionBand (int band) noexcept { auditionBand.store (band, std::memory_order_relaxed); }
    int getAuditionBand() const noexcept { return auditionBand.load (std::memory_order_relaxed); }

private:
    void parameterChanged (const juce::String& id, float newValue) override;
    void handleAsyncUpdate() override;

    juce::UndoManager undo { 30000, 200 };
    juce::AudioProcessorValueTreeState state;
    prism::params::Snapshotter snapshot;
    prism::IrHandoff handoff;
    prism::CompareSlots compare;
    prism::DesignWorker worker;
    prism::AudioEngine engine;
    prism::SpectrumAnalyzer analyzer;
    prism::AnalysisRecorder recorder;
    prism::AnalysisController analysis { recorder };
    prism::ProposalController proposals { compare, state, [this] { worker.requestUpdate(); } };
    prism::EngineControls controls;
    std::atomic<int> auditionBand { -1 };

    // Camino de bypass del host: retardo igual a la latencia reportada
    juce::AudioBuffer<float> bypassDelay;
    int bypassWrite = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PrismQAudioProcessor)
};
