// PRISM Q — Captura de audio para el análisis (Fase 2).
// El hilo de audio copia la entrada (antes de la ecualización) en un buffer reservado en prepare().
// La UI solo pide empezar/parar; el estado se comunica con atómicos. Nada se asigna en el hilo de audio.
#pragma once

#include <atomic>
#include <vector>

#include <juce_audio_basics/juce_audio_basics.h>

namespace prism
{
class AnalysisRecorder
{
public:
    enum State : int { Idle = 0, Recording = 1, Finished = 2 };

    static constexpr double kMaxSeconds = 30.0;     // capacidad del buffer
    static constexpr double kTargetActiveSeconds = 15.0; // se detiene solo al reunir esta cantidad de señal…
    static constexpr double kSoftLimitSeconds = 20.0;    // …o a los 20 s grabados si ya hay ≥ 5 s con señal
    static constexpr double kSoftLimitActive = 5.0;

    /** No es tiempo real (reserva memoria). Cancela cualquier grabación en curso. */
    void prepare (double sampleRate, int numChannels);

    // --- UI / hilo de mensajes
    void requestStart() noexcept { stopReq = false; startReq = true; }
    void requestStop() noexcept { stopReq = true; }
    void acknowledge() noexcept { int f = Finished; state.compare_exchange_strong (f, Idle); }
    /** Cancela desde la UI cuando no llega audio (el host no llama a processBlock). */
    void cancel() noexcept { startReq = false; int r = Recording; state.compare_exchange_strong (r, Idle); }
    int getState() const noexcept { return state.load(); }
    bool startPending() const noexcept { return startReq.load(); }
    double recordedSeconds() const noexcept { return fs > 0 ? written.load() / fs : 0.0; }
    double activeSeconds() const noexcept { return fs > 0 ? active.load() / fs : 0.0; }
    double getSampleRate() const noexcept { return fs; }
    /** Solo válido en estado Finished (el audio ya no escribe). */
    void copyOut (std::vector<float>& left, std::vector<float>& right) const;

    // --- Hilo de audio
    void push (const juce::AudioBuffer<float>& buffer) noexcept;

private:
    std::atomic<int> state { Idle };
    std::atomic<bool> startReq { false }, stopReq { false };
    std::atomic<int> written { 0 }, active { 0 };
    std::vector<float> data[2];
    int capacity = 0, channels = 0, targetActive = 0, softLimit = 0, softActive = 0;
    double fs = 0.0;
};
} // namespace prism
