#include "PluginProcessor.h"

#include "PluginEditor.h"

using namespace prism;

PrismQAudioProcessor::PrismQAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      state (*this, &undo, "PRISMQ", params::createLayout()),
      snapshot (state),
      worker (snapshot, handoff),
      engine (handoff)
{
    for (int b = 0; b < kMaxBands; ++b)
        for (auto* f : { "on", "type", "freq", "gain", "q", "slope", "place" })
            state.addParameterListener (params::bandId (b, f), this);
    state.addParameterListener (params::kIntensity, this);
    state.addParameterListener (params::kPhaseMode, this);
    state.state.setProperty ("version", params::kStateVersion, nullptr);
}

PrismQAudioProcessor::~PrismQAudioProcessor()
{
    cancelPendingUpdate();
    worker.stop();
}

bool PrismQAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return layouts.getMainInputChannelSet() == out;
}

void PrismQAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    const int numCh = juce::jlimit (1, 2, getTotalNumOutputChannels());
    worker.stop();
    engine.prepare (sampleRate, samplesPerBlock, numCh, snapshot.phaseMode());
    analyzer.setSampleRate (sampleRate);
    recorder.prepare (sampleRate, numCh);
    worker.configure (sampleRate, numCh);
    worker.start();

    const int latency = engine.latencyFor (snapshot.phaseMode());
    setLatencySamples (latency);
    bypassDelay.setSize (numCh, juce::jmax (1, engine.latencyFor (params::PhaseMode::Linear)));
    bypassDelay.clear();
    bypassWrite = 0;
}

void PrismQAudioProcessor::releaseResources() { worker.stop(); }

void PrismQAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    for (int ch = getTotalNumInputChannels(); ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, buffer.getNumSamples());

    snapshot.readBands (controls.bands);
    controls.intensity = snapshot.intensity();
    controls.mode = snapshot.phaseMode();
    controls.outGainDb = snapshot.outGainDb();
    controls.autoGain = snapshot.autoGain();
    controls.autoGainDb = worker.getAutoGainDb();
    controls.original = snapshot.original();

    recorder.push (buffer); // entrada sin procesar, para el análisis (solo copia mientras se escucha)

    if (engine.process (buffer, controls, &analyzer))
        triggerAsyncUpdate(); // la latencia cambió: notificar al host desde el hilo de mensajes
}

void PrismQAudioProcessor::processBlockBypassed (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    // Bypass del host con la misma latencia que el procesamiento activo
    const int latency = engine.latencyFor (engine.currentMode());
    if (latency == 0)
        return;
    const int numCh = juce::jmin (buffer.getNumChannels(), bypassDelay.getNumChannels());
    const int size = bypassDelay.getNumSamples();
    for (int i = 0; i < buffer.getNumSamples(); ++i)
    {
        for (int ch = 0; ch < numCh; ++ch)
        {
            const float x = buffer.getSample (ch, i);
            buffer.setSample (ch, i, bypassDelay.getSample (ch, bypassWrite));
            bypassDelay.setSample (ch, bypassWrite, x);
        }
        if (++bypassWrite >= juce::jmin (size, latency))
            bypassWrite = 0;
    }
}

void PrismQAudioProcessor::parameterChanged (const juce::String& id, float)
{
    if (id == params::kPhaseMode)
        return; // el cambio de latencia lo gestiona el motor con un fundido
    worker.requestUpdate();
}

void PrismQAudioProcessor::handleAsyncUpdate()
{
    setLatencySamples (engine.latencyFor (engine.currentMode()));
}

juce::AudioProcessorEditor* PrismQAudioProcessor::createEditor() { return new PrismQAudioProcessorEditor (*this); }

void PrismQAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto copy = state.copyState();
    copy.setProperty ("version", params::kStateVersion, nullptr);
    copy.removeChild (copy.getChildWithName ("ANALYSIS"), nullptr);
    copy.appendChild (analysis.toValueTree(), nullptr);
    if (auto xml = copy.createXml())
        copyXmlToBinary (*xml, destData);
}

void PrismQAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (state.state.getType()))
        {
            auto tree = juce::ValueTree::fromXml (*xml);
            const auto saved = tree.getChildWithName ("ANALYSIS").createCopy();
            tree.removeChild (tree.getChildWithName ("ANALYSIS"), nullptr);
            state.replaceState (tree);
            analysis.fromValueTree (saved);
            undo.clearUndoHistory();
            worker.requestUpdate();
        }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new PrismQAudioProcessor(); }
