// PRISM Q — Panel de resultados del análisis (Fase 2).
#pragma once

#include "../AnalysisController.h"
#include "Theme.h"

namespace prism
{
class AnalysisPanel final : public juce::Component
{
public:
    explicit AnalysisPanel (AnalysisController& controller);

    /** Llamar cuando cambie el controlador (fase o resumen). */
    void refresh();

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void paintMetrics (juce::Graphics&, juce::Rectangle<int>, const AnalysisSummary&);
    void paintFindings (juce::Graphics&, juce::Rectangle<int>, const AnalysisSummary&);

    AnalysisController& controller;
    juce::ComboBox correction;
    juce::Rectangle<int> colInstrument, colMetrics, colFindings, footer;
    bool updatingCombo = false;
};
} // namespace prism
