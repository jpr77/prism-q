#include "PluginEditor.h"

using namespace prism;

PrismQAudioProcessorEditor::PrismQAudioProcessorEditor (PrismQAudioProcessor& p)
    : AudioProcessorEditor (&p), processor (p), graph (p), bandPanel (p), analysisPanel (p.getAnalysis()), proposalPanel (p.getProposals(), p.getAnalysis()),
      inMeter (p.getEngine().inPeak, p.getTotalNumInputChannels(), "IN"),
      outMeter (p.getEngine().outPeak, p.getTotalNumOutputChannels(), "OUT")
{
    setLookAndFeel (&lnf);
    auto& state = p.getState();

    analyzeButton.setTooltip (theme::ui ("Escucha la pista (hasta 15 s de señal) y analiza espectro, dinámica, resonancias e instrumento. "
                                         "Pulsa de nuevo mientras escucha para analizar ya."));
    analyzeButton.onClick = [this]
    {
        auto& a = processor.getAnalysis();
        if (a.getPhase() == prism::AnalysisController::Phase::Listening) a.stopListening();
        else if (a.getPhase() != prism::AnalysisController::Phase::Analyzing)
        {
            processor.getProposals().listen (prism::CompareSlots::kOff);
            a.startListening();
        }
        if (! isSimpleMode()) showTab (Tab::Analysis);
    };
    addAndMakeVisible (analyzeButton);
    instrumentChip.setFont (theme::font (13.0f, true));
    instrumentChip.setColour (juce::Label::textColourId, theme::turquoise);
    addAndMakeVisible (instrumentChip);

    for (auto* t : { &tabProposals, &tabAnalysis, &tabBand })
    {
        t->setClickingTogglesState (false);
        addAndMakeVisible (*t);
    }
    tabProposals.onClick = [this] { showTab (Tab::Proposals); };
    tabAnalysis.onClick = [this] { showTab (Tab::Analysis); };
    tabBand.onClick = [this] { showTab (Tab::Band); };
    addChildComponent (analysisPanel);
    addChildComponent (proposalPanel);
    processor.getAnalysis().onChange = [this] { analysisChanged(); };
    processor.getProposals().onChange = [this] { proposalsChanged(); };

    modeButton.setTooltip (theme::ui ("Modo simple: analizar, comparar las tres propuestas y aplicar. "
                                      "Modo avanzado: además, edición de bandas, análisis detallado y opciones de fase."));
    modeButton.onClick = [this] { setSimpleMode (! isSimpleMode()); };
    addAndMakeVisible (modeButton);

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

    graph.onSelectionChanged = [this] (int b) { bandPanel.setBand (b); if (b >= 0 && ! isSimpleMode()) showTab (Tab::Band); };
    addAndMakeVisible (graph);
    addAndMakeVisible (bandPanel);
    addAndMakeVisible (inMeter);
    addAndMakeVisible (outMeter);

    setResizable (true, true);
    setResizeLimits (1000, 680, 2600, 1600);
    setSize (1240, 800);
    setWantsKeyboardFocus (true);
    showTab (Tab::Proposals);
    setSimpleMode (isSimpleMode());
    analysisChanged();
    startTimerHz (10);
}

void PrismQAudioProcessorEditor::showTab (Tab t)
{
    if (isSimpleMode()) t = Tab::Proposals;
    currentTab = t;
    proposalPanel.setVisible (t == Tab::Proposals);
    analysisPanel.setVisible (t == Tab::Analysis);
    bandPanel.setVisible (t == Tab::Band);
    tabProposals.setToggleState (t == Tab::Proposals, juce::dontSendNotification);
    tabAnalysis.setToggleState (t == Tab::Analysis, juce::dontSendNotification);
    tabBand.setToggleState (t == Tab::Band, juce::dontSendNotification);
    graph.setShowProposals (t == Tab::Proposals);
}

bool PrismQAudioProcessorEditor::isSimpleMode() const
{
    return (bool) processor.getState().state.getProperty ("uiSimple", false);
}

void PrismQAudioProcessorEditor::setSimpleMode (bool simple)
{
    processor.getState().state.setProperty ("uiSimple", simple, nullptr); // preferencia de interfaz, sin deshacer
    modeButton.setButtonText (simple ? "SIMPLE" : "AVANZADO");
    modeButton.setToggleState (simple, juce::dontSendNotification);
    for (juce::Component* c : { (juce::Component*) &tabAnalysis, (juce::Component*) &tabBand, (juce::Component*) &tabProposals,
                                (juce::Component*) &phaseBox, (juce::Component*) &autoGainButton, (juce::Component*) &outputLabel,
                                (juce::Component*) &output })
        c->setVisible (! simple);
    graph.setEditable (! simple);
    if (simple) graph.setSelectedBand (-1);
    showTab (simple ? Tab::Proposals : currentTab);
    resized();
}

void PrismQAudioProcessorEditor::proposalsChanged()
{
    proposalPanel.refresh();
    graph.repaint();
}

void PrismQAudioProcessorEditor::analysisChanged()
{
    using P = prism::AnalysisController::Phase;
    auto& a = processor.getAnalysis();
    const auto phase = a.getPhase();
    analyzeButton.setButtonText (phase == P::Listening ? theme::ui ("ESCUCHANDO · PARAR")
                                 : phase == P::Analyzing ? theme::ui ("ANALIZANDO…")
                                                         : juce::String ("ANALYZE"));
    analyzeButton.setToggleState (phase == P::Listening || phase == P::Analyzing, juce::dontSendNotification);
    analyzeButton.setEnabled (phase != P::Analyzing);
    if (auto s = a.getSummary(); s && phase != P::Listening && phase != P::Analyzing)
        instrumentChip.setText (juce::String::fromUTF8 (prism::analysis::instrumentName (s->effective()))
                                    + (s->userOverride ? juce::String() : "  " + juce::String (juce::roundToInt (100.0 * s->confidence)) + " %"),
                                juce::dontSendNotification);
    else
        instrumentChip.setText ({}, juce::dontSendNotification);
    if (phase == P::Error && ! isSimpleMode())
        showTab (Tab::Analysis);
    else if (phase == P::Done)
        showTab (Tab::Proposals); // el flujo continúa con la comparación A/B/C
    analysisPanel.refresh();
    proposalPanel.refresh();
    graph.repaint();
}

PrismQAudioProcessorEditor::~PrismQAudioProcessorEditor()
{
    stopTimer();
    processor.getAnalysis().onChange = nullptr;
    processor.getProposals().onChange = nullptr;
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
    if (processor.getAnalysis().getPhase() == prism::AnalysisController::Phase::Analyzing)
        analysisPanel.repaint(); // animación de progreso
    if (processor.getProposals().isGenerating())
        proposalPanel.repaint();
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
    // Comparación: 0 = Original, 1/2/3 = propuestas, Esc = dejar de comparar, Intro = aplicar la que suena
    auto& props = processor.getProposals();
    if (! mods.isAnyModifierKeyDown() && props.getSet() != nullptr)
    {
        const int code = k.getKeyCode();
        if (code >= '0' && code <= '3')
        {
            const int slot = code - '0';
            props.listen (props.getListening() == slot ? prism::CompareSlots::kOff : slot);
            showTab (Tab::Proposals);
            return true;
        }
        if (k == juce::KeyPress::escapeKey && props.getListening() != prism::CompareSlots::kOff)
        {
            props.listen (prism::CompareSlots::kOff);
            return true;
        }
        if (k == juce::KeyPress::returnKey && props.getListening() >= 1)
        {
            props.apply (props.getListening());
            return true;
        }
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

    analyzeButton.setBounds (header.removeFromLeft (170));
    header.removeFromLeft (8);
    instrumentChip.setBounds (header.removeFromLeft (190));
    undoButton.setBounds (header.removeFromLeft (64));
    header.removeFromLeft (6);
    redoButton.setBounds (header.removeFromLeft (64));
    header.removeFromLeft (16);
    phaseBox.setBounds (header.removeFromLeft (130).reduced (0, 2));
    header.removeFromLeft (10);
    autoGainButton.setBounds (header.removeFromLeft (100));
    header.removeFromLeft (6);
    originalButton.setBounds (header.removeFromLeft (96));
    modeButton.setBounds (header.removeFromRight (96));
    header.removeFromRight (8);
    statusLabel.setBounds (header.reduced (8, 0));

    auto bottom = r.removeFromBottom (isSimpleMode() ? 256 : 270).reduced (14, 8);
    auto meters = bottom.removeFromRight (90);
    inMeter.setBounds (meters.removeFromLeft (42));
    meters.removeFromLeft (6);
    outMeter.setBounds (meters);
    bottom.removeFromRight (10);
    auto globals = bottom.removeFromRight (isSimpleMode() ? 100 : 200);
    auto il = globals.removeFromLeft (100), ol = globals;
    intensityLabel.setBounds (il.removeFromTop (16));
    intensity.setBounds (il);
    outputLabel.setBounds (ol.removeFromTop (16));
    output.setBounds (ol);
    bottom.removeFromRight (10);
    if (! isSimpleMode())
    {
        auto tabs = bottom.removeFromTop (26);
        tabProposals.setBounds (tabs.removeFromLeft (112));
        tabs.removeFromLeft (6);
        tabAnalysis.setBounds (tabs.removeFromLeft (100));
        tabs.removeFromLeft (6);
        tabBand.setBounds (tabs.removeFromLeft (80));
        bottom.removeFromTop (4);
    }
    bandPanel.setBounds (bottom);
    analysisPanel.setBounds (bottom);
    proposalPanel.setBounds (bottom);

    graph.setBounds (r.reduced (14, 0));
}
