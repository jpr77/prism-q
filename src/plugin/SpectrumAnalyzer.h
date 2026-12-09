// PRISM Q — Analizador espectral en tiempo real para la UI.
// El hilo de audio escribe en FIFOs lock-free; la UI lee, calcula la FFT y suaviza.
#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>

namespace prism
{
class SpectrumAnalyzer
{
public:
    static constexpr int kFftOrder = 13; // 8192 puntos
    static constexpr int kFftSize = 1 << kFftOrder;

    SpectrumAnalyzer();

    // --- Hilo de audio (wait-free; descarta si la UI no consume)
    void pushPre (const float* data, int n) noexcept { push (pre, data, n); }
    void pushPost (const float* data, int n) noexcept { push (post, data, n); }

    // --- Hilo de mensajes
    void setSampleRate (double sr) noexcept { sampleRate.store (sr); }
    double getSampleRate() const noexcept { return sampleRate.load(); }
    /** Consume las FIFOs y recalcula los espectros. Devuelve true si hubo datos nuevos. */
    bool update();
    /** Nivel suavizado en 1/6 de octava (dBFS por banda, inclinación +4.5 dB/oct centrada en 1 kHz). */
    float levelPreDb (float freqHz) const noexcept { return levelAt (pre, freqHz); }
    float levelPostDb (float freqHz) const noexcept { return levelAt (post, freqHz); }

private:
    struct Channel
    {
        juce::AbstractFifo fifo { 1 << 15 };
        juce::HeapBlock<float> fifoData;
        std::vector<float> history;   // últimos kFftSize valores
        int historyWrite = 0;
        std::vector<float> smoothedDb; // kFftSize/2 + 1
        std::vector<double> powerPrefix; // suma acumulada de potencia, para suavizado en fracción de octava
    };

    void push (Channel& c, const float* data, int n) noexcept;
    bool drain (Channel& c);
    void compute (Channel& c);
    float levelAt (const Channel& c, float freqHz) const noexcept;

    Channel pre, post;
    juce::dsp::FFT fft { kFftOrder };
    std::vector<float> window, work;
    std::atomic<double> sampleRate { 48000.0 };
};

} // namespace prism
