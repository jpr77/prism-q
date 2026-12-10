// PRISM Q — PluginEditor: ventana principal.
#pragma once

#include "PluginProcessor.h"
#include "ui/AnalysisPanel.h"
#include "ui/BandPanel.h"
#include "ui/EqGraph.h"
#include "ui/LevelMeter.h"
#include "ui/ProposalPanel.h"
#include "ui/PrismLookAndFeel.h"

class PrismQAudioProcessorEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit PrismQAudioProcessorEditor (PrismQAudioProcessor&);
    ~PrismQAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

private:
    void timerCallback() override;

    PrismQAudioProcessor& processor;
    prism::PrismLookAndFeel lnf;
    juce::TooltipWindow tooltips { this, 500 };

    juce::TextButton analyzeButton { "ANALYZE" };
    juce::TextButton undoButton { "UNDO" }, redoButton { "REDO" }, historyButton { "HISTORIAL" };
    void showHistory();
    juce::ComboBox phaseBox;
    juce::TextButton autoGainButton { "AUTO GAIN" }, originalButton { "ORIGINAL" };
    juce::Slider intensity, output;
    juce::Label intensityLabel, outputLabel, statusLabel;

    prism::EqGraph graph;
    prism::BandPanel bandPanel;
    prism::AnalysisPanel analysisPanel;
    prism::ProposalPanel proposalPanel;
    juce::TextButton tabProposals { "PROPUESTAS" }, tabAnalysis { juce::String::fromUTF8 ("ANÁLISIS") }, tabBand { "BANDA" };
    juce::TextButton modeButton { "AVANZADO" };
    juce::Label instrumentChip;
    enum class Tab { Proposals, Analysis, Band };
    Tab currentTab = Tab::Proposals;
    void showTab (Tab t);
    void setSimpleMode (bool simple);
    bool isSimpleMode() const;
    void proposalsChanged();
    void analysisChanged();
    prism::LevelMeter inMeter, outMeter;

    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    using CA = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using BA = juce::AudioProcessorValueTreeState::ButtonAttachment;
    std::unique_ptr<CA> phaseAtt;
    std::unique_ptr<BA> autoGainAtt, originalAtt;
    std::unique_ptr<SA> intensityAtt, outputAtt;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PrismQAudioProcessorEditor)
};
