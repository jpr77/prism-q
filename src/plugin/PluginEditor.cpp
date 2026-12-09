#include "PluginEditor.h"

using namespace prism;

PrismQAudioProcessorEditor::PrismQAudioProcessorEditor (PrismQAudioProcessor& p)
    : AudioProcessorEditor (&p), processor (p), graph (p), bandPanel (p),
      inMeter (p.getEngine().inPeak, p.getTotalNumInputChannels(), "IN"),
      outMeter (p.getEngine().outPeak, p.getTotalNumOutputChannels(), "OUT")
{
    setLookAndFeel (&lnf);
    auto& state = p.getState();

    // Fase 2: el análisis aún no existe. Se muestra deshabilitado e identificado, nunca simulado.
    analyzeButton.setEnabled (false);
    analyzeButton.setTooltip (theme::ui ("Disponible en la Fase 2: análisis del audio e identificación del instrumento."));
    addAndMakeVisible (analyzeButton);

    undoButton.onClick = [this] { processor.getUndoManager().undo(); };
    redoButton.onClick = [this] { processor.getUndoManager().redo(); };
    undoButton.setTooltip ("Deshacer (Ctrl+Z)");
    redoButton.setTooltip ("Rehacer (Ctrl+Shift+Z / Ctrl+Y)");
    addAndMakeVisible (undoButton);
    addAndMakeVisible (redoButton);

    phaseBox.addItemList ({ theme::ui ("Fase mínima"), "Fase lineal" }, 1);
    phaseBox.setTooltip (theme::ui ("Fase lineal: sin distorsión de fase, añade latencia (~85 ms a 48 kHz) y pre-ringing."));
    phaseAtt = std::make_unique<CA> (state, params::kPhaseMode, phaseBox);
    addAndMakeVisible (phaseBox);

    for (auto* b : { &autoGainButton, &originalButton })
    {
        b->setClickingTogglesState (true);
        addAndMakeVisible (*b);
    }
    autoGainButton.setTooltip (theme::ui ("Compensa el cambio de sonoridad estimado de la curva (ponderación K, BS.1770)."));
    originalButton.setTooltip (theme::ui ("Escucha la señal original, alineada en tiempo y sin la ganancia de salida."));
    autoGainAtt = std::make_unique<BA> (state, params::kAutoGain, autoGainButton);
    originalAtt = std::make_unique<BA> (state, params::kOriginal, originalButton);

    for (auto* s : { &intensity, &output })
    {
        s->setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        s->setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        s->setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 16);
        s->setColour (juce::Slider::rotarySliderFillColourId, theme::turquoise);
        addAndMakeVisible (*s);
    }
    intensity.setDoubleClickReturnValue (true, 100.0);
    output.setDoubleClickReturnValue (true, 0.0);
    intensityAtt = std::make_unique<SA> (state, params::kIntensity, intensity);
    outputAtt = std::make_unique<SA> (state, params::kOutGain, output);
    intensity.setTextValueSuffix (" %");
    output.setTextValueSuffix (" dB");

    for (auto [l, t] : { std::pair { &intensityLabel, "INTENSIDAD" }, std::pair { &outputLabel, "SALIDA" } })
    {
        l->setText (t, juce::dontSendNotification);
        l->setJustificationType (juce::Justification::centred);
        l->setColour (juce::Label::textColourId, theme::textDim);
        l->setFont (theme::font (11.0f, true));
        addAndMakeVisible (*l);
    }
    statusLabel.setColour (juce::Label::textColourId, theme::textDim);
    statusLabel.setFont (theme::font (12.0f));
    statusLabel.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (statusLabel);

    graph.onSelectionChanged = [this] (int b) { bandPanel.setBand (b); };
    addAndMakeVisible (graph);
    addAndMakeVisible (bandPanel);
    addAndMakeVisible (inMeter);
    addAndMakeVisible (outMeter);

    setResizable (true, true);
    setResizeLimits (900, 580, 2600, 1600);
    setSize (1160, 720);
    setWantsKeyboardFocus (true);
    startTimerHz (8);
}

PrismQAudioProcessorEditor::~PrismQAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void PrismQAudioProcessorEditor::timerCallback()
{
    auto& undo = processor.getUndoManager();
    undoButton.setEnabled (undo.canUndo());
    redoButton.setEnabled (undo.canRedo());

    juce::String s;
    const int latency = processor.getLatencySamples();
    const double sr = processor.getSampleRate() > 0 ? processor.getSampleRate() : 48000.0;
    if (latency > 0)
        s << "Latencia " << juce::String (1000.0 * latency / sr, 1) << " ms   ";
    if (autoGainButton.getToggleState())
        s << "Auto gain " << juce::String (processor.getAutoGainDb(), 1) << " dB";
    statusLabel.setText (s, juce::dontSendNotification);
}

bool PrismQAudioProcessorEditor::keyPressed (const juce::KeyPress& k)
{
    auto& undo = processor.getUndoManager();
    const auto mods = k.getModifiers();
    if (mods.isCommandDown() && k.getKeyCode() == 'Z')
    {
        mods.isShiftDown() ? undo.redo() : undo.undo();
        return true;
    }
    if (mods.isCommandDown() && k.getKeyCode() == 'Y')
    {
        undo.redo();
        return true;
    }
    return false;
}

void PrismQAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (theme::background);
    auto header = getLocalBounds().removeFromTop (64).reduced (18, 0);

    // Logotipo: prisma (triángulo) con dispersión de color
    auto logo = header.removeFromLeft (36).toFloat().withSizeKeepingCentre (28.0f, 26.0f);
    juce::Path prismShape;
    prismShape.addTriangle (logo.getCentreX(), logo.getY(), logo.getRight(), logo.getBottom(), logo.getX(), logo.getBottom());
    g.setGradientFill (theme::horizontalGradient (logo));
    g.strokePath (prismShape, juce::PathStrokeType (2.0f, juce::PathStrokeType::mitered));
    g.setColour (theme::text);
    g.setFont (theme::font (22.0f, true));
    g.drawText ("PRISM", header.removeFromLeft (76).withTrimmedLeft (8), juce::Justification::centredLeft);
    g.setGradientFill (theme::horizontalGradient (header.removeFromLeft (30).toFloat()));
    g.drawText ("Q", header.withWidth (30).translated (-30, 0), juce::Justification::centredLeft);
}

void PrismQAudioProcessorEditor::resized()
{
    auto r = getLocalBounds();
    auto header = r.removeFromTop (64).reduced (18, 12);
    header.removeFromLeft (150); // logotipo

    analyzeButton.setBounds (header.removeFromLeft (110));
    header.removeFromLeft (16);
    undoButton.setBounds (header.removeFromLeft (64));
    header.removeFromLeft (6);
    redoButton.setBounds (header.removeFromLeft (64));
    header.removeFromLeft (16);
    phaseBox.setBounds (header.removeFromLeft (130).reduced (0, 2));
    header.removeFromLeft (10);
    autoGainButton.setBounds (header.removeFromLeft (100));
    header.removeFromLeft (6);
    originalButton.setBounds (header.removeFromLeft (96));
    statusLabel.setBounds (header.reduced (8, 0));

    auto bottom = r.removeFromBottom (150).reduced (14, 8);
    auto meters = bottom.removeFromRight (90);
    inMeter.setBounds (meters.removeFromLeft (42));
    meters.removeFromLeft (6);
    outMeter.setBounds (meters);
    bottom.removeFromRight (10);
    auto globals = bottom.removeFromRight (200);
    auto il = globals.removeFromLeft (100), ol = globals;
    intensityLabel.setBounds (il.removeFromTop (16));
    intensity.setBounds (il);
    outputLabel.setBounds (ol.removeFromTop (16));
    output.setBounds (ol);
    bottom.removeFromRight (10);
    bandPanel.setBounds (bottom);

    graph.setBounds (r.reduced (14, 0));
}
