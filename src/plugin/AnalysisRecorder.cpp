#include "AnalysisRecorder.h"

namespace prism
{
void AnalysisRecorder::prepare (double sampleRate, int numChannels)
{
    state = Idle;
    startReq = false;
    stopReq = false;
    fs = sampleRate;
    channels = juce::jlimit (1, 2, numChannels);
    capacity = (int) (kMaxSeconds * fs);
    targetActive = (int) (kTargetActiveSeconds * fs);
    softLimit = (int) (kSoftLimitSeconds * fs);
    softActive = (int) (kSoftLimitActive * fs);
    for (int c = 0; c < 2; ++c)
        data[c].assign (c < channels ? (size_t) capacity : 0, 0.0f);
    written = 0;
    active = 0;
}

void AnalysisRecorder::push (const juce::AudioBuffer<float>& buffer) noexcept
{
    if (startReq.exchange (false))
    {
        written = 0;
        active = 0;
        stopReq = false;
        state = Recording;
    }
    if (state.load() != Recording || capacity == 0)
        return;
    if (stopReq.exchange (false))
    {
        state = Finished;
        return;
    }

    const int n = juce::jmin (buffer.getNumSamples(), capacity - written.load());
    const int numCh = juce::jmin (channels, buffer.getNumChannels());
    const int w = written.load();
    float peak = 0.0f;
    for (int c = 0; c < numCh; ++c)
    {
        const float* src = buffer.getReadPointer (c);
        std::copy (src, src + n, data[c].data() + w);
        const auto r = juce::FloatVectorOperations::findMinAndMax (src, n);
        peak = juce::jmax (peak, std::abs (r.getStart()), std::abs (r.getEnd()));
    }
    // Con entrada mono y bus estéreo, duplicar no es necesario: el análisis trata R vacío como mono.
    written = w + n;
    if (peak > 0.001f) // > -60 dBFS: hay señal
        active = active.load() + n;
    if (written.load() >= capacity || active.load() >= targetActive
        || (written.load() >= softLimit && active.load() >= softActive))
        state = Finished;
}

void AnalysisRecorder::copyOut (std::vector<float>& left, std::vector<float>& right) const
{
    const auto n = (size_t) written.load();
    left.assign (data[0].begin(), data[0].begin() + (long) n);
    if (channels > 1)
        right.assign (data[1].begin(), data[1].begin() + (long) n);
    else
        right.clear();
}
} // namespace prism
