// PRISM Q — Hilo de fondo: diseño de FIR de fase lineal y cálculo de auto gain.
// Entrega los resultados al hilo de audio sin bloqueos (ranura atómica de un elemento).
#pragma once

#include <atomic>
#include <functional>
#include <mutex>
#include <optional>
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>

#include "CompareSlots.h"
#include "Parameters.h"

namespace prism
{
/** IR listo para cargar en juce::dsp::Convolution (se transfiere por movimiento, sin copiar). */
struct IrPackage
{
    juce::AudioBuffer<float> direct; // hLL / hRR (o mono)
    juce::AudioBuffer<float> cross;  // hRL / hLR (estéreo con bandas M/S); 1 muestra a cero si no hace falta
    bool needsCross = false;
    double sampleRate = 0.0;
    int latency = 0;
};

/** Ranura de un solo elemento entre el hilo de fondo (productor) y el de audio (consumidor). */
class IrHandoff
{
public:
    /** Productor. Devuelve false si el consumidor está tomando el paquete (reintentar luego). */
    bool publish (IrPackage&& p);
    /** Consumidor (hilo de audio): wait-free. Devuelve el paquete si hay uno nuevo. */
    IrPackage* tryAcquire() noexcept;
    /** Consumidor: libera la ranura tras mover los buffers. */
    void release() noexcept;

private:
    enum State : int { Free = 0, Ready = 1, Writing = 2, Taking = 3 };
    std::atomic<int> state { Free };
    IrPackage slot;
};

class DesignWorker : private juce::Thread
{
public:
    DesignWorker (params::Snapshotter& snapshot, IrHandoff& handoff, const CompareSlots* compare = nullptr);
    ~DesignWorker() override;

    void configure (double sampleRate, int numChannels);
    void requestUpdate() noexcept { version.fetch_add (1); notify(); }
    void start();
    void stop();

    float getAutoGainDb() const noexcept { return autoGainDb.load(); }

    /** Estimador del cambio de sonoridad sobre la señal analizada (Fase 4). Si devuelve un valor, el auto
        gain lo usa en lugar de la estimación con ruido rosa. Se llama en el hilo de diseño. */
    using LoudnessEstimator = std::function<std::optional<double> (const BandArray&, double intensity)>;
    void setLoudnessEstimator (LoudnessEstimator e) { std::lock_guard<std::mutex> l (estimatorLock); estimator = std::move (e); }
    /** Para pruebas: número de diseños completados. */
    int getDesignCount() const noexcept { return designs.load(); }

private:
    void run() override;
    void designNow();

    params::Snapshotter& snapshot;
    const CompareSlots* compare = nullptr;
    IrHandoff& handoff;
    std::atomic<double> fs { 48000.0 };
    std::atomic<int> channels { 2 };
    std::atomic<int> version { 1 };
    std::atomic<float> autoGainDb { 0.0f };
    std::atomic<int> designs { 0 };
    int doneVersion = 0;
    std::mutex estimatorLock;
    LoudnessEstimator estimator;
};

} // namespace prism
