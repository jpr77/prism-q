#include "BandPanel.h"

namespace prism
{
BandPanel::BandPanel (PrismQAudioProcessor& p) : processor (p), state (p.getState())
{
    onButton.setClickingTogglesState (true);
    onButton.setTooltip (theme::ui ("Desactiva la banda sin perder sus ajustes."));
    onButton.onClick = [this] { processor.getUndoManager().beginNewTransaction (onButton.getToggleState() ? "Activar banda" : "Desactivar banda"); };
    lockButton.setClickingTogglesState (false);
    lockButton.setTooltip (theme::ui ("Protege la banda: un análisis nuevo o aplicar una propuesta no la cambia y las propuestas cuentan con ella."));
    lockButton.onClick = [this] { if (band >= 0) processor.getProposals().setLocked (band, ! processor.getProposals().isLocked (band)); timerCallback(); };
    soloButton.setClickingTogglesState (false);
    soloButton.setTooltip (theme::ui ("Escucha solo la región de frecuencias de esta banda (sin subir el volumen). También: Alt + clic mantenido en el nodo."));
    soloButton.onClick = [this] { if (band >= 0) processor.setAuditionBand (processor.getAuditionBand() == band ? -1 : band); timerCallback(); };
    restoreButton.setTooltip (theme::ui ("Devuelve esta banda a los valores de la propuesta aplicada."));
    restoreButton.onClick = [this] { if (band >= 0) processor.getProposals().restoreBand (band); };
    deleteButton.onClick = [this]
    {
        if (band < 0 || processor.getProposals().isLocked (band)) return;
        processor.getUndoManager().beginNewTransaction ("Eliminar banda " + juce::String (band + 1));
        if (auto* p = state.getParameter (params::bandId (band, "on"))) p->setValueNotifyingHost (0.0f);
    };
    for (auto* b : { &onButton, &lockButton, &soloButton, &restoreButton, &deleteButton })
        addAndMakeVisible (*b);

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
    freq.setNumDecimalPlacesToDisplay (1);
    gain.setNumDecimalPlacesToDisplay (2);
    q.setNumDecimalPlacesToDisplay (2);
    transactionOnEdit (freq, "Frecuencia");
    transactionOnEdit (gain, "Ganancia");
    transactionOnEdit (q, "Q");
    // Solo cuando el usuario abre el desplegable (los cambios que llegan del host no abren transacciones)
    type.onPopupOpened = [this] { processor.getUndoManager().beginNewTransaction ("Tipo"); };
    slope.onPopupOpened = [this] { processor.getUndoManager().beginNewTransaction ("Pendiente"); };
    place.onPopupOpened = [this] { processor.getUndoManager().beginNewTransaction (theme::ui ("Ubicación")); };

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

void BandPanel::transactionOnEdit (EditSlider& s, const juce::String& what)
{
    // Un arrastre completo = una acción; un valor escrito en la caja = otra. Los cambios que llegan del
    // gráfico o de la automatización no abren transacciones (pertenecen a la acción de quien los hace).
    s.onDragStart = [this, what] { processor.getUndoManager().beginNewTransaction (what); };
    s.onTextEdit = [this, what] { processor.getUndoManager().beginNewTransaction (what); };
}

void BandPanel::setBand (int b)
{
    onAtt.reset(); typeAtt.reset(); slopeAtt.reset(); placeAtt.reset();
    freqAtt.reset(); gainAtt.reset(); qAtt.reset();
    band = b;

    const bool visible = band >= 0;
    for (juce::Component* c : std::initializer_list<juce::Component*> { &onButton, &lockButton, &soloButton, &restoreButton, &deleteButton,
                                                                        &type, &slope, &place, &freq, &gain, &q,
                                                                        &freqLabel, &gainLabel, &qLabel, &typeLabel, &slopeLabel, &placeLabel })
        c->setVisible (visible);

    if (visible)
    {
        onAtt = std::make_unique<BA> (state, params::bandId (band, "active"), onButton);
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
    auto& props = processor.getProposals();
    const bool locked = props.isLocked (band);
    lockButton.setToggleState (locked, juce::dontSendNotification);
    lockButton.setButtonText (locked ? "BLOQUEADA" : "BLOQUEAR");
    soloButton.setToggleState (processor.getAuditionBand() == band, juce::dontSendNotification);
    const bool modified = props.isBandModified (band);
    restoreButton.setEnabled (modified);
    deleteButton.setEnabled (! locked);
    for (auto* s : { &freq, &gain, &q }) s->setEnabled (! locked && (s != &gain || typeHasGain (t)));
    type.setEnabled (! locked);
    if (modified != lastModified) { lastModified = modified; repaint(); }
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
        g.drawText (theme::ui ("Doble clic en el gráfico para crear una banda; doble clic en un nodo para escribir valores exactos. "
                              "Arrastra (Shift = fino, Ctrl = solo ganancia), rueda para Q, Shift + clic para seleccionar varias, "
                              "Alt + clic mantenido para escuchar la banda aislada, Supr para eliminar, clic derecho para más opciones."),
                    getLocalBounds().reduced (20), juce::Justification::centred, true);
        return;
    }
    const auto c = theme::bandColour (band);
    g.setColour (c);
    g.fillEllipse ((float) header.getX(), (float) header.getY() + 4.0f, 12.0f, 12.0f);
    g.setColour (theme::text);
    g.setFont (theme::font (16.0f, true));
    g.drawText ("BANDA " + juce::String (band + 1), header.withTrimmedLeft (20).removeFromTop (20), juce::Justification::centredLeft);
    if (lastModified)
    {
        g.setColour (theme::violet);
        g.setFont (theme::font (11.0f));
        g.drawText ("modificada", header.withTrimmedLeft (20).withTrimmedTop (20).removeFromTop (14), juce::Justification::centredLeft);
    }
}

void BandPanel::resized()
{
    auto r = getLocalBounds().reduced (14, 10);
    auto left = r.removeFromLeft (230);
    left.removeFromTop (38);
    auto row1 = left.removeFromTop (28);
    onButton.setBounds (row1.removeFromLeft (72));
    row1.removeFromLeft (6);
    lockButton.setBounds (row1.removeFromLeft (100));
    left.removeFromTop (6);
    auto row2 = left.removeFromTop (28);
    soloButton.setBounds (row2.removeFromLeft (72));
    row2.removeFromLeft (6);
    restoreButton.setBounds (row2.removeFromLeft (100));
    left.removeFromTop (6);
    deleteButton.setBounds (left.removeFromTop (28).withWidth (100));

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
