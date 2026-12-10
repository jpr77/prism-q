// PRISM Q — Gráfico de ecualización interactivo con analizador espectral.
#pragma once

#include <functional>

#include "../PluginProcessor.h"
#include "Theme.h"
#include "analysis/EqOptimizer.h"
#include "core/CurveModel.h"

namespace prism
{
class EqGraph final : public juce::Component, private juce::Timer
{
public:
    explicit EqGraph (PrismQAudioProcessor& p);
    ~EqGraph() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    int getSelectedBand() const noexcept { return selected; }
    void setSelectedBand (int b);
    std::function<void (int)> onSelectionChanged;

    /** Muestra las tres propuestas superpuestas (pestaña PROPUESTAS o modo simple). */
    void setShowProposals (bool shouldShow) { showProposals = shouldShow; repaint(); }
    /** En modo simple el gráfico solo muestra; no se editan bandas con el ratón. */
    void setEditable (bool shouldBeEditable) { editable = shouldBeEditable; }

private:
    void timerCallback() override;
    void refreshModel();

    float xForFreq (float f) const noexcept;
    float freqForX (float x) const noexcept;
    float yForDb (float db) const noexcept;
    float dbForY (float y) const noexcept;
    float yForSpectrumDb (float db) const noexcept;
    juce::Point<float> nodePosition (int band) const;
    int hitTestNode (juce::Point<float> p) const;

    float getParam (int band, const char* field) const;
    void setParam (int band, const char* field, float value);
    void beginGesture (int band);
    void endGesture (int band);
    void showBandMenu (int band);

    void drawGrid (juce::Graphics&);
    void drawSpectrum (juce::Graphics&);
    void drawCurves (juce::Graphics&);
    void drawNodes (juce::Graphics&);
    void drawAnalysisOverlay (juce::Graphics&);
    void drawProposals (juce::Graphics&);

    PrismQAudioProcessor& processor;
    juce::AudioProcessorValueTreeState& state;
    CurveModel model;
    BandArray bands {};

    juce::Rectangle<float> plot;
    float dbRange = 18.0f;
    int selected = -1, hovered = -1, dragging = -1;
    juce::Point<float> dragStart;
    float dragStartFreq = 0.0f, dragStartGain = 0.0f;
    bool dragShift = false;

    std::vector<float> preLevels, postLevels; // por píxel

    // Caché de curvas: solo se recalculan cuando cambian parámetros, tamaño o escala
    bool curvesDirty = true;
    double lastIntensity = -1.0;
    float lastRange = 0.0f;
    juce::Path totalPath, bandPaths[kMaxBands];

    // Propuestas A/B/C superpuestas
    bool showProposals = false, editable = true;
    std::shared_ptr<const analysis::CandidateSet> proposalSet;
    double proposalIntensity = -1.0;
    juce::Rectangle<float> proposalPlot;
    float proposalRange = 0.0f;
    std::array<juce::Path, 3> proposalPaths;
};
} // namespace prism
