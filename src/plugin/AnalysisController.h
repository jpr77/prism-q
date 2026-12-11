// PRISM Q — Controlador del análisis: Escuchar → Analizar (hilo de fondo) → Resultado.
// Vive en el hilo de mensajes; el análisis se ejecuta en un hilo propio de baja prioridad.
#pragma once

#include <functional>
#include <memory>
#include <mutex>
#include <optional>

#include <juce_data_structures/juce_data_structures.h>
#include <juce_events/juce_events.h>

#include "AnalysisRecorder.h"
#include "analysis/AnalysisEngine.h"

namespace prism
{
/** Resumen persistente del análisis (lo que se guarda en el proyecto y muestra la UI). */
struct AnalysisSummary
{
    analysis::Instrument detected = analysis::Instrument::Unknown;
    std::optional<analysis::Instrument> userOverride;
    double confidence = 0;
    std::vector<std::pair<analysis::Instrument, double>> alternatives; // top 4
    std::vector<std::pair<std::string, float>> tags;                   // top 6 etiquetas del modelo
    double lufs = -144, lra = 0, peakDbfs = -144, crestDb = 0, correlation = 1, width = 0, noiseFloor = -144;
    double medianF0 = 0, durationSec = 0, processingSec = 0;
    double sampleRate = 48000.0, percussiveRatio = 0; // Fase 3: entrada del generador de propuestas
    bool stereo = false;
    std::vector<analysis::Finding> findings;
    std::vector<analysis::Resonance> resonances;
    std::vector<float> curveFreqs, curveDb; // espectro analizado, 1/6 oct
    analysis::LevelProfile levelProfile;     // Fase 6

    analysis::Instrument effective() const noexcept { return userOverride.value_or (detected); }
};

class AnalysisController final : private juce::Timer, private juce::Thread
{
public:
    enum class Phase { Idle, Listening, Analyzing, Done, Error };

    explicit AnalysisController (AnalysisRecorder& recorder);
    ~AnalysisController() override;

    void startListening();
    void stopListening(); // analiza lo grabado hasta ahora

    Phase getPhase() const noexcept { return phase; }
    juce::String getMessage() const { return message; }
    double listenedSeconds() const noexcept { return recorder.activeSeconds(); }
    std::shared_ptr<const AnalysisSummary> getSummary() const;

    /** Corrección manual del instrumento (nullopt = volver al detectado). Recalcula los hallazgos. */
    void setOverride (std::optional<analysis::Instrument> instrument);

    juce::ValueTree toValueTree() const;
    void fromValueTree (const juce::ValueTree& v);

    /** Se llama en el hilo de mensajes cuando cambia la fase o el resumen. */
    std::function<void()> onChange;
    /** Se llama (en cualquier hilo) cada vez que cambia el resumen: análisis nuevo, corrección o restauración. */
    std::function<void (std::shared_ptr<const AnalysisSummary>, bool restoredFromProject)> onSummaryChanged;

    /** Para pruebas: espera a que termine un análisis en curso. */
    std::shared_ptr<const analysis::AnalysisResult> getLastResult() const;

private:
    void timerCallback() override;
    void run() override;
    void finishAnalysis (std::shared_ptr<analysis::AnalysisResult> result);
    void notify() { if (onChange) onChange(); }

    AnalysisRecorder& recorder;
    Phase phase = Phase::Idle;
    juce::String message;
    std::vector<float> jobLeft, jobRight;
    double jobRate = 0;
    bool stopRequested = false;
    double lastRecorded = -1.0;
    int stalledTicks = 0;

    mutable std::mutex mutex;
    std::shared_ptr<const AnalysisSummary> summary;
    std::shared_ptr<const analysis::AnalysisResult> lastResult;
    std::shared_ptr<bool> alive = std::make_shared<bool> (true);
};

/** Etiquetador compartido por todas las instancias (se carga una vez desde los recursos del plugin). */
const analysis::VggTagger& sharedTagger();

} // namespace prism
