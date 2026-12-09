// PRISM Q — Medidor de pico (entrada o salida), lectura de atómicos del motor.
#pragma once

#include <atomic>

#include "Theme.h"

namespace prism
{
class LevelMeter final : public juce::Component, private juce::Timer
{
public:
    LevelMeter (std::atomic<float>* peaks, int numChannels, juce::String label)
        : source (peaks), channels (numChannels), name (std::move (label))
    {
        startTimerHz (30);
    }

    void setNumChannels (int n) { channels = juce::jlimit (1, 2, n); }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setColour (theme::textDim);
        g.setFont (theme::font (11.0f, true));
        g.drawText (name, r.removeFromBottom (14.0f), juce::Justification::centred);
        const float barW = (r.getWidth() - 4.0f) / 2.0f;
        for (int ch = 0; ch < 2; ++ch)
        {
            auto bar = juce::Rectangle<float> (r.getX() + (float) ch * (barW + 4.0f), r.getY(), barW, r.getHeight());
            g.setColour (theme::panelRaised);
            g.fillRoundedRectangle (bar, 3.0f);
            const float db = juce::Decibels::gainToDecibels (level[ch], -60.0f);
            const float prop = juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 66.0f);
            auto fill = bar.withTop (bar.getBottom() - bar.getHeight() * prop);
            juce::ColourGradient grad (theme::turquoise, 0.0f, bar.getBottom(), theme::violet, 0.0f, bar.getY(), false);
            g.setGradientFill (grad);
            g.fillRoundedRectangle (fill, 3.0f);
            if (clip[ch] > 0)
            {
                g.setColour (theme::warning);
                g.fillRoundedRectangle (bar.withHeight (4.0f), 2.0f);
            }
            const float zeroY = bar.getBottom() - bar.getHeight() * (60.0f / 66.0f);
            g.setColour (theme::textFaint);
            g.drawHorizontalLine (juce::roundToInt (zeroY), bar.getX(), bar.getRight());
        }
    }

    void mouseDown (const juce::MouseEvent&) override { clip[0] = clip[1] = 0; }

private:
    void timerCallback() override
    {
        const float p0 = source[0].exchange (0.0f);
        const float p1 = channels > 1 ? source[1].exchange (0.0f) : p0;
        for (int ch = 0; ch < 2; ++ch)
        {
            const float p = ch == 0 ? p0 : p1;
            level[ch] = juce::jmax (p, level[ch] * 0.85f);
            if (p > 1.0f)
                clip[ch] = 1;
        }
        repaint();
    }

    std::atomic<float>* source;
    int channels;
    juce::String name;
    float level[2] {};
    int clip[2] {};
};
} // namespace prism
