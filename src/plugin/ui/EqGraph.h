// PRISM Q — Gráfico de ecualización interactivo con analizador espectral.
#pragma once

#include <bitset>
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
    bool keyPressed (const juce::KeyPress&) override;

    int getSelectedBand() const noexcept { return selected; }
    void setSelectedBand (int b);
    std::function<void (int)> onSelectionChanged;

    /** Muestra las tres propuestas superpuestas (pestaña PROPUESTAS o modo simple). */
    void setShowProposals (bool shouldShow) { showProposals = shouldShow; repaint(); }
    /** Si es false el gráfico solo muestra (no se usa hoy: ambos modos permiten editar). */
    void setEditable (bool shouldBeEditable) { editable = shouldBeEditable; }
    /** Modo simple: solo arrastrar, rueda y crear/eliminar; sin menús avanzados ni selección múltiple. */
    void setSimple (bool isSimple) { simple = isSimple; }
    /** Curva de la propuesta aplicada, en discontinuo, como referencia mientras se personaliza. */
    void setShowReference (bool shouldShow) { showReference = shouldShow; repaint(); }
    bool getShowReference() const noexcept { return showReference; }
    bool isBandSelected (int b) const noexcept { return b >= 0 && b < kMaxBands && multi[(size_t) b]; }
    /** Abre el editor de valores exactos (frecuencia, ganancia, Q) de una banda. */
    void showValueEditor (int band);
    void deleteBands (const std::vector<int>& list);
    /** Posición del nodo de una banda (también para pruebas de interacción). */
    juce::Point<float> getNodePosition (int band) const { return nodePosition (band); }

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
    void drawReference (juce::Graphics&);
    std::vector<int> selectionList() const;
    void beginTransaction (const juce::String& name);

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
    std::array<bool, kMaxBands> lastActive {};
    float lastRange = 0.0f;
    juce::Path totalPath, bandPaths[kMaxBands];

    // Propuestas A/B/C superpuestas
    bool showProposals = false, editable = true, simple = false, showReference = true;
    std::bitset<kMaxBands> multi;          // selección (la banda 'selected' es la principal)
    std::array<bool, kMaxBands> active {}; // banda existente pero desactivada → false
    struct DragStart { float freq = 0, gain = 0; };
    std::array<DragStart, kMaxBands> dragStarts {};
    bool dragGainOnly = false, auditioning = false;
    juce::uint32 lastWheelMs = 0;
    juce::Path referencePath;
    juce::String referenceKey;
    std::shared_ptr<const analysis::CandidateSet> proposalSet;
    double proposalIntensity = -1.0;
    juce::Rectangle<float> proposalPlot;
    float proposalRange = 0.0f;
    std::array<juce::Path, 3> proposalPaths;
};
} // namespace prism
