#include "PluginProcessor.h"

#include "PluginEditor.h"

using namespace prism;

PrismQAudioProcessor::PrismQAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      state (*this, &undo, "PRISMQ", params::createLayout()),
      snapshot (state),
      worker (snapshot, handoff, &compare),
      engine (handoff)
{
    for (int b = 0; b < kMaxBands; ++b)
        for (auto* f : { "on", "type", "freq", "gain", "q", "slope", "place", "active" })
            state.addParameterListener (params::bandId (b, f), this);
    state.addParameterListener (params::kIntensity, this);
    state.addParameterListener (params::kPhaseMode, this);
    state.state.setProperty ("version", params::kStateVersion, nullptr);
    analysis.onSummaryChanged = [this] (std::shared_ptr<const prism::AnalysisSummary> s, bool restored) { proposals.regenerate (std::move (s), ! restored); };
    // Auto gain: si hay un análisis, se estima sobre el espectro real de la pista (no sobre ruido rosa)
    worker.setLoudnessEstimator ([this] (const prism::BandArray& b, double intensity) { return proposals.loudnessChangeOnSignal (b, intensity); });
}

PrismQAudioProcessor::~PrismQAudioProcessor()
{
    analysis.onSummaryChanged = nullptr;
    worker.stop();
    worker.setLoudnessEstimator ({});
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

    // Comparación A/B/C: la curva y la compensación vienen de las ranuras (sin bloqueos ni memoria nueva)
    const int listening = compare.read (controls.bands, controls.compareGainDb);
    controls.compare = listening != prism::CompareSlots::kOff;
    if (controls.compare)
        controls.original = listening == prism::CompareSlots::kOriginal;

    // Escucha aislada de una banda (la banda puede estar desactivada: se escucha su región igualmente)
    const int solo = auditionBand.load (std::memory_order_relaxed);
    controls.audition = solo >= 0 && solo < prism::kMaxBands;
    if (controls.audition)
    {
        float f = 1000.0f, q = 1.0f;
        snapshot.readAudition (solo, f, q);
        controls.auditionFreq = f;
        controls.auditionQ = q;
    }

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
    copy.removeChild (copy.getChildWithName ("PROPOSALS"), nullptr);
    copy.appendChild (proposals.toValueTree(), nullptr);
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
            const auto savedProposals = tree.getChildWithName ("PROPOSALS").createCopy();
            tree.removeChild (tree.getChildWithName ("PROPOSALS"), nullptr);
            proposals.listen (prism::CompareSlots::kOff);
            proposals.fromValueTree (savedProposals);
            // Migración: un estado antiguo no tiene los parámetros añadidos después (p. ej. la dinámica de la Fase 6).
            // JUCE los dejaría con el valor ACTUAL de la instancia; se fijan explícitamente a su valor por defecto para
            // que un proyecto antiguo suene igual que cuando se guardó.
            for (auto* p : getParameters())
                if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
                    if (! tree.getChildWithProperty ("id", rp->paramID).isValid())
                    {
                        juce::ValueTree child ("PARAM");
                        child.setProperty ("id", rp->paramID, nullptr);
                        child.setProperty ("value", rp->convertFrom0to1 (rp->getDefaultValue()), nullptr);
                        tree.appendChild (child, nullptr);
                    }
            state.replaceState (tree);
            analysis.fromValueTree (saved);
            undo.clearUndoHistory();
            worker.requestUpdate();
        }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new PrismQAudioProcessor(); }
