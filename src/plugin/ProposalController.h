// PRISM Q — Propuestas A/B/C (Fase 3): generación en segundo plano, escucha comparativa a igual
// sonoridad, comparación a ciegas y aplicación con deshacer. Vive en el hilo de mensajes.
#pragma once

#include <functional>
#include <memory>

#include <juce_audio_processors/juce_audio_processors.h>

#include "AnalysisController.h"
#include "CompareSlots.h"
#include "analysis/CandidateGenerator.h"

namespace prism
{
class ProposalController final : private juce::Timer
{
public:
    ProposalController (CompareSlots& slots, juce::AudioProcessorValueTreeState& state,
                        std::function<void()> bandSourceChanged);
    ~ProposalController() override;

    /** Recalcula las propuestas para un análisis (nullptr = borrar). Cualquier hilo. */
    void regenerate (std::shared_ptr<const AnalysisSummary> summary);
    bool isGenerating() const noexcept { return generating.load(); }
    std::shared_ptr<const analysis::CandidateSet> getSet() const;

    /** -1 nada, 0 Original, 1..3 posición mostrada (en modo ciego no coincide con A..C). */
    void listen (int displaySlot);
    int getListening() const noexcept { return listening; }
    /** Propuesta real (0..2) que hay detrás de una posición mostrada (1..3). */
    int candidateForDisplay (int displaySlot) const noexcept;

    void setBlind (bool shouldBeBlind);
    bool isBlind() const noexcept { return blind; }
    bool isRevealed() const noexcept { return revealed; }

    /** Aplica la propuesta mostrada en displaySlot (1..3) a las bandas, como una acción deshacible. */
    void apply (int displaySlot);
    /** Clave ("A".."C") de la última propuesta aplicada en esta sesión, o vacío. */
    juce::String getAppliedKey() const { return appliedKey; }
    /** Elecciones hechas a ciegas, por propuesta (A, B, C). Se guardan en el proyecto. */
    std::array<int, 3> getBlindVotes() const noexcept { return votes; }

    /** Compensación de sonoridad de una posición de escucha a la intensidad actual. */
    float matchGainDbFor (int displaySlot) const;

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

    CompareSlots& slots;
    juce::AudioProcessorValueTreeState& state;
    std::function<void()> bandSourceChanged;
    std::atomic<float>* intensityPct = nullptr;

    mutable std::mutex mutex;
    std::shared_ptr<const analysis::CandidateSet> set;
    analysis::SuggestInput input; // espectro con el que se estiman las compensaciones
    std::atomic<bool> generating { false };
    std::atomic<int> jobCounter { 0 };

    int listening = CompareSlots::kOff;
    bool blind = false, revealed = false;
    std::array<int, 3> order { 0, 1, 2 }; // posición mostrada 1..3 → propuesta
    std::array<int, 3> votes { 0, 0, 0 };
    juce::String appliedKey;
    float lastIntensity = -1.0f;

    std::shared_ptr<bool> alive = std::make_shared<bool> (true);
    juce::ThreadPool pool { juce::ThreadPoolOptions {}.withThreadName ("PRISM Q propuestas").withNumberOfThreads (1) };
};

} // namespace prism
