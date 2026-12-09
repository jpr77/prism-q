#include "BandPanel.h"

namespace prism
{
BandPanel::BandPanel (PrismQAudioProcessor& p) : processor (p), state (p.getState())
{
    onButton.setClickingTogglesState (true);
    addAndMakeVisible (onButton);

    type.addItemList (params::filterTypeNames(), 1);
    slope.addItemList (params::slopeNames(), 1);
    place.addItemList (params::placementNames(), 1);
    for (auto* c : { &type, &slope, &place })
        addAndMakeVisible (*c);

    for (auto* s : { &freq, &gain, &q })
    {
        s->setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        s->setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        s->setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 18);
        s->setDoubleClickReturnValue (false, 0.0);
        addAndMakeVisible (*s);
    }
    gain.setDoubleClickReturnValue (true, 0.0);

    auto setupLabel = [this] (juce::Label& l, const juce::String& t)
    {
        l.setText (t, juce::dontSendNotification);
        l.setJustificationType (juce::Justification::centred);
        l.setColour (juce::Label::textColourId, theme::textDim);
        addAndMakeVisible (l);
    };
    setupLabel (freqLabel, "FREQ");
    setupLabel (gainLabel, "GAIN");
    setupLabel (qLabel, "Q");
    setupLabel (typeLabel, "TIPO");
    setupLabel (slopeLabel, "PENDIENTE");
    setupLabel (placeLabel, "CANAL");

    setBand (-1);
    startTimerHz (10);
}

BandPanel::~BandPanel() { stopTimer(); }

void BandPanel::setBand (int b)
{
    onAtt.reset(); typeAtt.reset(); slopeAtt.reset(); placeAtt.reset();
    freqAtt.reset(); gainAtt.reset(); qAtt.reset();
    band = b;

    const bool visible = band >= 0;
    for (juce::Component* c : std::initializer_list<juce::Component*> { &onButton, &type, &slope, &place, &freq, &gain, &q,
                                                                        &freqLabel, &gainLabel, &qLabel, &typeLabel, &slopeLabel, &placeLabel })
        c->setVisible (visible);

    if (visible)
    {
        onAtt = std::make_unique<BA> (state, params::bandId (band, "on"), onButton);
        typeAtt = std::make_unique<CA> (state, params::bandId (band, "type"), type);
        slopeAtt = std::make_unique<CA> (state, params::bandId (band, "slope"), slope);
        placeAtt = std::make_unique<CA> (state, params::bandId (band, "place"), place);
        freqAtt = std::make_unique<SA> (state, params::bandId (band, "freq"), freq);
        gainAtt = std::make_unique<SA> (state, params::bandId (band, "gain"), gain);
        qAtt = std::make_unique<SA> (state, params::bandId (band, "q"), q);
        const auto c = theme::bandColour (band);
        for (auto* s : { &freq, &gain, &q })
            s->setColour (juce::Slider::rotarySliderFillColourId, c);
        gain.setTextValueSuffix (" dB");
        timerCallback();
    }
    repaint();
}

void BandPanel::timerCallback()
{
    if (band < 0)
        return;
    const auto t = (FilterType) (int) state.getRawParameterValue (params::bandId (band, "type"))->load();
    const bool isCut = t == FilterType::LowCut || t == FilterType::HighCut;
    slope.setEnabled (isCut);
    gain.setEnabled (typeHasGain (t));
}

void BandPanel::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (2.0f);
    g.setColour (theme::panel);
    g.fillRoundedRectangle (r, 10.0f);

    auto header = getLocalBounds().reduced (14, 10).removeFromLeft (120);
    if (band < 0)
    {
        g.setColour (theme::textDim);
        g.setFont (theme::font (14.0f));
        g.drawText (theme::ui ("Doble clic en el gráfico para crear una banda. Arrastra para mover, rueda para Q, "
                              "Shift para ajuste fino, clic derecho para tipo y canal."),
                    getLocalBounds().reduced (20), juce::Justification::centred, true);
        return;
    }
    const auto c = theme::bandColour (band);
    g.setColour (c);
    g.fillEllipse ((float) header.getX(), (float) header.getY() + 4.0f, 12.0f, 12.0f);
    g.setColour (theme::text);
    g.setFont (theme::font (16.0f, true));
    g.drawText ("BANDA " + juce::String (band + 1), header.withTrimmedLeft (20).removeFromTop (20), juce::Justification::centredLeft);
}

void BandPanel::resized()
{
    auto r = getLocalBounds().reduced (14, 10);
    auto left = r.removeFromLeft (120);
    left.removeFromTop (30);
    onButton.setBounds (left.removeFromTop (28).withWidth (70));

    auto combos = r.removeFromLeft (180);
    const int rowH = juce::jmin (40, combos.getHeight() / 3);
    auto row = [&] (juce::Label& l, juce::ComboBox& c)
    {
        auto line = combos.removeFromTop (rowH);
        l.setBounds (line.removeFromLeft (76));
        l.setJustificationType (juce::Justification::centredLeft);
        c.setBounds (line.reduced (0, 4));
    };
    row (typeLabel, type);
    row (slopeLabel, slope);
    row (placeLabel, place);

    r.removeFromLeft (16);
    const int knobW = juce::jmin (110, r.getWidth() / 3);
    for (auto [s, l] : { std::pair { &freq, &freqLabel }, std::pair { &gain, &gainLabel }, std::pair { &q, &qLabel } })
    {
        auto col = r.removeFromLeft (knobW);
        l->setBounds (col.removeFromTop (16));
        s->setBounds (col);
    }
}
} // namespace prism
