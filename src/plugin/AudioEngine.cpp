#include "AudioEngine.h"

#include <cmath>

#include "SpectrumAnalyzer.h"
#include "core/FirDesigner.h"

namespace prism
{
AudioEngine::AudioEngine (IrHandoff& h) : handoff (h) {}

void AudioEngine::prepare (double sampleRate, int maxBlockSize, int numChannels, params::PhaseMode initialMode)
{
    fs = sampleRate;
    maxBlock = juce::jmax (1, maxBlockSize);
    channels = juce::jlimit (1, 2, numChannels);
    linearLatency = (linearPhaseLength (fs) - 1) / 2;

    iir.prepare (fs);

    convDirect.prepare ({ fs, (juce::uint32) maxBlock, (juce::uint32) channels });
    convCross.prepare ({ fs, (juce::uint32) maxBlock, 2 });
    irLoaded = false;
    crossNeeded = false;
    crossHoldSamples = 0;

    for (int c = 0; c < 2; ++c)
    {
        wetD[c].allocate ((size_t) maxBlock, true);
        dryD[c].allocate ((size_t) maxBlock, true);
        delayBuf[c].allocate ((size_t) linearLatency, true);
    }
    delayWrite = 0;
    convIn.setSize (channels, maxBlock);
    convOut.setSize (channels, maxBlock);
    crossIn.setSize (2, maxBlock);
    crossOut.setSize (2, maxBlock);
    monoScratch.allocate ((size_t) maxBlock, true);

    activeMode = initialMode;
    modeGain = 1.0;
    modeFadeStep = 1.0 / (0.010 * fs);
    gainAlpha = std::exp (-1.0 / (0.030 * fs));
    originalStep = 1.0 / (0.020 * fs);
    outGainLin = 1.0;
    originalMix = 0.0;
    auditionStep = 1.0 / (0.015 * fs);
    auditionMix = 0.0;
    auditionPrimed = false;
    autoGainDbSmoothed = 0.0;
    for (auto& s : auditionState) s.reset();

    for (int c = 0; c < 2; ++c)
    {
        inPeak[c] = 0.0f;
        outPeak[c] = 0.0f;
    }
}

void AudioEngine::updateAudition (const EngineControls& c, int n) noexcept
{
    if (! c.audition && auditionMix <= 0.0)
    {
        auditionPrimed = false;
        for (auto& s : auditionState) s.reset();
        return;
    }
    const double tF = std::log (juce::jlimit (20.0, 0.45 * fs, c.auditionFreq));
    const double tQ = std::log (juce::jlimit (0.3, 12.0, c.auditionQ));
    if (! auditionPrimed)
    {
        auditionLogF = tF;
        auditionLogQ = tQ;
        auditionPrimed = true;
    }
    else
    {
        const double a = std::exp (-(double) n / (0.030 * fs)); // τ 30 ms al seguir una banda que se mueve
        auditionLogF = tF + a * (auditionLogF - tF);
        auditionLogQ = tQ + a * (auditionLogQ - tQ);
    }
    BandParams bp;
    bp.enabled = true;
    bp.type = FilterType::BandPass;
    bp.freqHz = std::exp (auditionLogF);
    bp.q = std::exp (auditionLogQ);
    BandDesign d;
    designBand (bp, 1.0, fs, d);
    auditionCoeffs = d.sections[0];
}

void AudioEngine::reset()
{
    iir.reset();
    convDirect.reset();
    convCross.reset();
    for (int c = 0; c < 2; ++c)
        juce::FloatVectorOperations::clear (delayBuf[c].get(), linearLatency);
}

void AudioEngine::pickUpNewIr() noexcept
{
    auto* pkg = handoff.tryAcquire();
    if (pkg == nullptr)
        return;

    if (pkg->sampleRate == fs && pkg->direct.getNumChannels() == channels && pkg->latency == linearLatency)
    {
        using C = juce::dsp::Convolution;
        convDirect.loadImpulseResponse (std::move (pkg->direct), fs, channels == 2 ? C::Stereo::yes : C::Stereo::no,
                                        C::Trim::no, C::Normalise::no);
        if (channels == 2)
        {
            convCross.loadImpulseResponse (std::move (pkg->cross), fs, C::Stereo::yes, C::Trim::no, C::Normalise::no);
            if (pkg->needsCross)
                crossNeeded = true;
            else if (crossNeeded)
            {
                // Seguir procesando el convolucionador cruzado mientras hace crossfade hacia cero
                crossNeeded = false;
                crossHoldSamples = (int) (0.5 * fs);
            }
        }
        irLoaded = true;
    }
    handoff.release();
}

bool AudioEngine::process (juce::AudioBuffer<float>& buffer, const EngineControls& c, SpectrumAnalyzer* analyzer) noexcept
{
    const int numCh = juce::jmin (buffer.getNumChannels(), channels);
    const int total = buffer.getNumSamples();
    if (numCh <= 0 || total <= 0)
        return false;

    pickUpNewIr();
    iir.setBands (c.bands, c.intensity);

    bool latencyChanged = false;
    for (int pos = 0; pos < total; pos += maxBlock)
    {
        // Cambio de modo: solo cuando la salida ya se desvaneció por completo
        if (c.mode != activeMode && modeGain <= 0.0)
        {
            activeMode = c.mode;
            reset();
            latencyChanged = true;
        }

        const int n = juce::jmin (maxBlock, total - pos);
        float* io[2] = { buffer.getWritePointer (0, pos), numCh > 1 ? buffer.getWritePointer (1, pos) : nullptr };
        processChunk (io, numCh, n, c, analyzer);
    }
    return latencyChanged;
}

void AudioEngine::processChunk (float* const* io, int numCh, int n, const EngineControls& c, SpectrumAnalyzer* analyzer) noexcept
{
    // --- Entrada: medidores y analizador
    for (int ch = 0; ch < numCh; ++ch)
    {
        const auto range = juce::FloatVectorOperations::findMinAndMax (io[ch], n);
        const float p = juce::jmax (std::abs (range.getStart()), std::abs (range.getEnd()));
        if (p > inPeak[ch].load (std::memory_order_relaxed))
            inPeak[ch].store (p, std::memory_order_relaxed);
    }
    auto pushMono = [&] (bool pre)
    {
        if (analyzer == nullptr)
            return;
        float* m = monoScratch.get();
        if (numCh == 2)
        {
            juce::FloatVectorOperations::add (m, io[0], io[1], n);
            juce::FloatVectorOperations::multiply (m, 0.5f, n);
        }
        else
            juce::FloatVectorOperations::copy (m, io[0], n);
        if (pre) analyzer->pushPre (m, n);
        else     analyzer->pushPost (m, n);
    };
    pushMono (true);

    double* wet[2] = { wetD[0].get(), wetD[1].get() };
    double* dry[2] = { dryD[0].get(), dryD[1].get() };
    for (int ch = 0; ch < numCh; ++ch)
        for (int i = 0; i < n; ++i)
            wet[ch][i] = dry[ch][i] = (double) io[ch][i];

    // --- Camino seco retrasado (alineado con la fase lineal); se alimenta siempre
    if (activeMode == params::PhaseMode::Linear)
    {
        for (int i = 0; i < n; ++i)
        {
            for (int ch = 0; ch < numCh; ++ch)
            {
                const double delayed = delayBuf[ch][delayWrite];
                delayBuf[ch][delayWrite] = dry[ch][i];
                dry[ch][i] = delayed;
            }
            if (++delayWrite >= linearLatency)
                delayWrite = 0;
        }
    }

    // --- Procesamiento principal
    if (activeMode == params::PhaseMode::Minimum)
    {
        iir.process (wet, numCh, n);
        for (int b = 0; b < kMaxBands; ++b)
        {
            const auto& band = iir.getBand (b);
            dynGainDb[b].store ((float) band.getDynamicGainDb(), std::memory_order_relaxed);
            dynRunning[b].store (band.isDynamicRunning(), std::memory_order_relaxed);
        }
    }
    else if (! irLoaded)
    {
        for (int ch = 0; ch < numCh; ++ch)
            std::copy (dry[ch], dry[ch] + n, wet[ch]); // aún sin IR: salida plana pero con la latencia correcta
    }
    else
    {
        for (int ch = 0; ch < numCh; ++ch)
            for (int i = 0; i < n; ++i)
                convIn.setSample (ch, i, (float) wet[ch][i]);

        juce::dsp::AudioBlock<float> inBlock (convIn.getArrayOfWritePointers(), (size_t) numCh, (size_t) n);
        juce::dsp::AudioBlock<float> outBlock (convOut.getArrayOfWritePointers(), (size_t) numCh, (size_t) n);
        convDirect.process (juce::dsp::ProcessContextNonReplacing<float> (inBlock, outBlock));

        const bool runCross = numCh == 2 && (crossNeeded || crossHoldSamples > 0);
        if (runCross)
        {
            juce::FloatVectorOperations::copy (crossIn.getWritePointer (0), convIn.getReadPointer (1), n); // R
            juce::FloatVectorOperations::copy (crossIn.getWritePointer (1), convIn.getReadPointer (0), n); // L
            juce::dsp::AudioBlock<float> cin (crossIn.getArrayOfWritePointers(), 2, (size_t) n);
            juce::dsp::AudioBlock<float> cout (crossOut.getArrayOfWritePointers(), 2, (size_t) n);
            convCross.process (juce::dsp::ProcessContextNonReplacing<float> (cin, cout));
            juce::FloatVectorOperations::add (convOut.getWritePointer (0), crossOut.getReadPointer (0), n);
            juce::FloatVectorOperations::add (convOut.getWritePointer (1), crossOut.getReadPointer (1), n);
            if (! crossNeeded)
                crossHoldSamples = juce::jmax (0, crossHoldSamples - n);
        }

        for (int ch = 0; ch < numCh; ++ch)
            for (int i = 0; i < n; ++i)
                wet[ch][i] = (double) convOut.getSample (ch, i);
    }

    // --- Ganancia de salida, Original y fundido de cambio de modo
    // El auto gain se suaviza más despacio (τ 150 ms) que la salida: editar bandas no produce saltos de volumen.
    {
        const double target = c.autoGain ? (double) c.autoGainDb : 0.0;
        const double a = std::exp (-(double) n / (0.150 * fs));
        autoGainDbSmoothed = target + a * (autoGainDbSmoothed - target);
        if (std::abs (autoGainDbSmoothed - target) < 1e-4) autoGainDbSmoothed = target;
    }
    // Durante la comparación la salida y el auto gain no intervienen: solo la compensación a igual sonoridad.
    const double targetGain = juce::Decibels::decibelsToGain (c.compare ? (double) c.compareGainDb
                                                                         : (double) c.outGainDb + autoGainDbSmoothed);
    updateAudition (c, n);
    const double targetAudition = c.audition ? 1.0 : 0.0;
    const double targetOriginal = c.original ? 1.0 : 0.0;
    const bool modeSwitching = c.mode != activeMode;

    for (int i = 0; i < n; ++i)
    {
        outGainLin = targetGain + gainAlpha * (outGainLin - targetGain);
        if (originalMix < targetOriginal) originalMix = juce::jmin (targetOriginal, originalMix + originalStep);
        else if (originalMix > targetOriginal) originalMix = juce::jmax (targetOriginal, originalMix - originalStep);
        if (modeSwitching) modeGain = juce::jmax (0.0, modeGain - modeFadeStep);
        else if (modeGain < 1.0) modeGain = juce::jmin (1.0, modeGain + modeFadeStep);

        if (auditionMix < targetAudition) auditionMix = juce::jmin (targetAudition, auditionMix + auditionStep);
        else if (auditionMix > targetAudition) auditionMix = juce::jmax (targetAudition, auditionMix - auditionStep);

        for (int ch = 0; ch < numCh; ++ch)
        {
            double processed = wet[ch][i] * outGainLin;
            if (auditionMix > 0.0 || c.audition)
            {
                // El filtro corre también durante el fundido de entrada para tener estado al mezclar
                const double a = processSection (auditionCoeffs, auditionState[ch], processed);
                processed += auditionMix * (a - processed);
            }
            const double y = (originalMix <= 0.0 ? processed : processed + originalMix * (dry[ch][i] - processed)) * modeGain;
            io[ch][i] = (float) y;
        }
    }

    for (int ch = 0; ch < numCh; ++ch)
    {
        const auto range = juce::FloatVectorOperations::findMinAndMax (io[ch], n);
        const float p = juce::jmax (std::abs (range.getStart()), std::abs (range.getEnd()));
        if (p > outPeak[ch].load (std::memory_order_relaxed))
            outPeak[ch].store (p, std::memory_order_relaxed);
    }
    pushMono (false);
}

} // namespace prism
