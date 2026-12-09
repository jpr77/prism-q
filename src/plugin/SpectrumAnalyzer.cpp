#include "SpectrumAnalyzer.h"

#include <cmath>

namespace prism
{
SpectrumAnalyzer::SpectrumAnalyzer()
{
    for (auto* c : { &pre, &post })
    {
        c->fifoData.allocate ((size_t) c->fifo.getTotalSize(), true);
        c->history.assign ((size_t) kFftSize, 0.0f);
        c->smoothedDb.assign ((size_t) kFftSize / 2 + 1, -120.0f);
        c->powerPrefix.assign ((size_t) kFftSize / 2 + 2, 0.0);
    }
    window.resize ((size_t) kFftSize);
    for (int i = 0; i < kFftSize; ++i)
        window[(size_t) i] = 0.5f - 0.5f * std::cos (2.0f * juce::MathConstants<float>::pi * (float) i / (float) (kFftSize - 1));
    work.assign ((size_t) kFftSize * 2, 0.0f);
}

void SpectrumAnalyzer::push (Channel& c, const float* data, int n) noexcept
{
    const auto scope = c.fifo.write (juce::jmin (n, c.fifo.getFreeSpace()));
    if (scope.blockSize1 > 0) std::copy (data, data + scope.blockSize1, c.fifoData.get() + scope.startIndex1);
    if (scope.blockSize2 > 0) std::copy (data + scope.blockSize1, data + scope.blockSize1 + scope.blockSize2, c.fifoData.get() + scope.startIndex2);
}

bool SpectrumAnalyzer::drain (Channel& c)
{
    const int ready = c.fifo.getNumReady();
    if (ready == 0)
        return false;
    const auto scope = c.fifo.read (ready);
    auto take = [&] (int start, int size)
    {
        for (int i = 0; i < size; ++i)
        {
            c.history[(size_t) c.historyWrite] = c.fifoData[start + i];
            c.historyWrite = (c.historyWrite + 1) % kFftSize;
        }
    };
    take (scope.startIndex1, scope.blockSize1);
    take (scope.startIndex2, scope.blockSize2);
    return true;
}

void SpectrumAnalyzer::compute (Channel& c)
{
    for (int i = 0; i < kFftSize; ++i)
        work[(size_t) i] = c.history[(size_t) ((c.historyWrite + i) % kFftSize)] * window[(size_t) i];
    std::fill (work.begin() + kFftSize, work.end(), 0.0f);
    fft.performFrequencyOnlyForwardTransform (work.data(), true);

    // Normalización: seno a 0 dBFS -> 0 dB (ventana Hann: ganancia coherente 0.5)
    const float norm = 2.0f / (0.5f * (float) kFftSize);
    for (size_t k = 0; k < c.smoothedDb.size(); ++k)
    {
        const float db = juce::Decibels::gainToDecibels (work[k] * norm, -140.0f);
        float& s = c.smoothedDb[k];
        s = db > s ? s + 0.6f * (db - s) : s + 0.12f * (db - s); // ataque rápido, caída lenta
    }
    c.powerPrefix[0] = 0.0;
    for (size_t k = 0; k < c.smoothedDb.size(); ++k)
        c.powerPrefix[k + 1] = c.powerPrefix[k] + std::pow (10.0, c.smoothedDb[k] / 10.0);
}

bool SpectrumAnalyzer::update()
{
    const bool a = drain (pre);
    const bool b = drain (post);
    if (a) compute (pre);
    if (b) compute (post);
    return a || b;
}

float SpectrumAnalyzer::levelAt (const Channel& c, float freqHz) const noexcept
{
    // Promedio de potencia en ±1/12 de octava (ancho total 1/6 de octava), como mínimo un bin
    const double sr = sampleRate.load();
    const double binHz = sr / (double) kFftSize;
    const int maxBin = (int) c.smoothedDb.size() - 1;
    const int lo = juce::jlimit (1, maxBin, (int) std::floor (freqHz * 0.94387 / binHz));
    const int hi = juce::jlimit (lo + 1, maxBin + 1, (int) std::ceil (freqHz * 1.05946 / binHz) + 1);
    const double meanPower = (c.powerPrefix[(size_t) hi] - c.powerPrefix[(size_t) lo]) / (double) (hi - lo);
    const float v = (float) (10.0 * std::log10 (juce::jmax (meanPower, 1.0e-14)));
    const float tilt = 4.5f * std::log2 (juce::jmax (1.0f, freqHz) / 1000.0f);
    return v + tilt;
}

} // namespace prism
