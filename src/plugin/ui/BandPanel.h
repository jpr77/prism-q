// PRISM Q — Panel de la banda seleccionada (modo Advanced).
#pragma once

#include "../PluginProcessor.h"
#include "Theme.h"

namespace prism
{
class BandPanel final : public juce::Component, private juce::Timer
{
public:
    explicit BandPanel (PrismQAudioProcessor& p);
    ~BandPanel() override;

    void setBand (int band);
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;

    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    using CA = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using BA = juce::AudioProcessorValueTreeState::ButtonAttachment;

    PrismQAudioProcessor& processor;
    juce::AudioProcessorValueTreeState& state;
    int band = -1;

    juce::TextButton onButton { "ON" };
    juce::ComboBox type, slope, place;
    juce::Slider freq, gain, q;
    juce::Label freqLabel, gainLabel, qLabel, typeLabel, slopeLabel, placeLabel;

    std::unique_ptr<BA> onAtt;
    std::unique_ptr<CA> typeAtt, slopeAtt, placeAtt;
    std::unique_ptr<SA> freqAtt, gainAtt, qAtt;
};
} // namespace prism
