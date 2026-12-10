// PRISM Q — Propuestas A/B/C: generación en segundo plano, escucha comparativa a igual sonoridad,
// comparación a ciegas, aplicación con deshacer (Fase 3) y personalización (Fase 4): bloqueo de bandas,
// versión personalizada de cada propuesta, restauración por banda o completa y comparación de la versión
// personalizada con la original. Vive en el hilo de mensajes.
#pragma once

#include <functional>
#include <memory>
#include <optional>

#include <juce_audio_processors/juce_audio_processors.h>

#include "AnalysisController.h"
#include "CompareSlots.h"
#include "Parameters.h"
#include "analysis/CandidateGenerator.h"

namespace prism
{
class ProposalController final : private juce::Timer
{
public:
    ProposalController (CompareSlots& slots, juce::AudioProcessorValueTreeState& state,
                        std::function<void()> bandSourceChanged);
    ~ProposalController() override;

    /** Recalcula las propuestas para un análisis (nullptr = borrar). Cualquier hilo.
        newAnalysis = false al restaurar un proyecto: se conservan las versiones personalizadas. */
    void regenerate (std::shared_ptr<const AnalysisSummary> summary, bool newAnalysis = true);
    bool isGenerating() const noexcept { return generating.load(); }
    std::shared_ptr<const analysis::CandidateSet> getSet() const;

    /** -1 nada, 0 Original, 1..3 posición mostrada (en modo ciego no coincide con A..C),
        CompareSlots::kCurrent = las bandas actuales (versión personalizada) a igual sonoridad. */
    void listen (int displaySlot);
    int getListening() const noexcept { return listening; }
    /** Propuesta real (0..2) que hay detrás de una posición mostrada (1..3). */
    int candidateForDisplay (int displaySlot) const noexcept;
    int displayForCandidate (int candidate) const noexcept;

    void setBlind (bool shouldBeBlind);
    bool isBlind() const noexcept { return blind; }
    bool isRevealed() const noexcept { return revealed; }

    /** Aplica la propuesta mostrada en displaySlot (1..3) como una acción deshacible. Si esa propuesta ya
        se había personalizado, se recupera la versión personalizada; las bandas bloqueadas no cambian. */
    void apply (int displaySlot);
    juce::String getAppliedKey() const { return activeCandidate >= 0 ? juce::String::charToString ((juce::juce_wchar) ('A' + activeCandidate)) : juce::String(); }
    int getActiveCandidate() const noexcept { return activeCandidate; }
    std::array<int, 3> getBlindVotes() const noexcept { return votes; }

    // --- Personalización (Fase 4)
    /** La propuesta aplicada tal como se generó (curva de referencia). */
    std::optional<BandArray> getAppliedOriginal() const;
    bool isModified() const;              // las bandas actuales difieren de la propuesta aplicada
    bool isBandModified (int band) const;
    bool hasCustomVersion (int candidate) const noexcept { return custom[(size_t) juce::jlimit (0, 2, candidate)].has_value(); }
    void restoreBand (int band);          // deshacible
    void restoreAll();                    // deshacible; descarta la versión personalizada guardada

    // --- Bloqueo de bandas (Fase 4)
    void setLocked (int band, bool locked);
    bool isLocked (int band) const noexcept { return band >= 0 && band < kMaxBands && locks[(size_t) band]; }

    /** Compensación de sonoridad de una posición de escucha a la intensidad actual. */
    float matchGainDbFor (int displaySlot) const;
    /** Cambio de sonoridad de unas bandas sobre la señal analizada (para el auto gain). Cualquier hilo. */
    std::optional<double> loudnessChangeOnSignal (const BandArray& bands, double intensity) const;

    juce::ValueTree toValueTree() const;
    void fromValueTree (const juce::ValueTree& v);

    std::function<void()> onChange;

    /** Para pruebas: espera a que termine la generación en curso. */
    bool waitForGeneration (int timeoutMs);

private:
    void timerCallback() override;
    void updateMatchGains();
    void notify() { if (onChange) onChange(); }
    void setParam (const juce::String& id, float value);
    void writeBand (int band, const BandParams& p);
    void syncTree();
    BandArray currentBands() const; // bandas tal como están (enabled = existe; las desactivadas cuentan)
    void startGeneration (std::shared_ptr<const AnalysisSummary> summary, bool newAnalysis);

    CompareSlots& slots;
    juce::AudioProcessorValueTreeState& state;
    std::function<void()> bandSourceChanged;
    std::atomic<float>* intensityPct = nullptr;
    params::Snapshotter snapshot;

    mutable std::mutex mutex;
    std::shared_ptr<const analysis::CandidateSet> set;
    std::array<BandArray, 3> composed {};   // propuestas con las bandas bloqueadas en su sitio
    analysis::SuggestInput input;           // espectro con el que se estiman las compensaciones
    std::shared_ptr<const AnalysisSummary> lastSummary;
    std::atomic<bool> generating { false };
    std::atomic<int> jobCounter { 0 };

    int listening = CompareSlots::kOff;
    bool blind = false, revealed = false;
    std::array<int, 3> order { 0, 1, 2 }; // posición mostrada 1..3 → propuesta
    std::array<int, 3> votes { 0, 0, 0 };
    std::array<bool, kMaxBands> locks {};
    int activeCandidate = -1;
    std::array<std::optional<BandArray>, 3> applied, custom;
    float lastIntensity = -1.0f;
    BandArray lastCurrent {};

    std::shared_ptr<bool> alive = std::make_shared<bool> (true);
    juce::ThreadPool pool { juce::ThreadPoolOptions {}.withThreadName ("PRISM Q propuestas").withNumberOfThreads (1) };
};

/** Serialización compacta de un conjunto de bandas (para el estado del proyecto). */
juce::String bandsToString (const BandArray& bands);
BandArray bandsFromString (const juce::String& s);

} // namespace prism
