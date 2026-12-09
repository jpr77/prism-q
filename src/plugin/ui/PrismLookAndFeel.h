#pragma once

#include "Theme.h"

namespace prism
{
class PrismLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    PrismLookAndFeel();

    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool highlighted, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool highlighted, bool down) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override { return theme::font (13.0f); }
    juce::Font getTextButtonFont (juce::TextButton&, int) override { return theme::font (13.0f, true); }
    juce::Font getLabelFont (juce::Label&) override { return theme::font (12.5f); }
    juce::Font getPopupMenuFont() override { return theme::font (14.0f); }
    void drawPopupMenuBackground (juce::Graphics&, int w, int h) override;
};
} // namespace prism
