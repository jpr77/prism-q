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
    historyButton.setTooltip (theme::ui ("Historial de cambios: elige un punto para volver a él."));
    historyButton.onClick = [this] { showHistory(); };
    addAndMakeVisible (historyButton);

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
    intensity.onDragStart = [this] { processor.getUndoManager().beginNewTransaction ("Intensidad"); };
    output.onDragStart = [this] { processor.getUndoManager().beginNewTransaction ("Salida"); };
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
    // Versión y commit exacto de esta compilación (permite comprobar que un binario corresponde al código auditado)
    statusLabel.setTooltip (juce::String ("PRISM Q ") + PRISM_VERSION_STRING + " · build " + PRISM_BUILD_COMMIT);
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
                                (juce::Component*) &phaseBox, (juce::Component*) &outputLabel, (juce::Component*) &output,
                                (juce::Component*) &historyButton })
        c->setVisible (! simple);
    // Modo simple: el gráfico sigue siendo editable para ajustes básicos (arrastrar, rueda, crear y eliminar)
    graph.setSimple (simple);
    showTab (simple ? Tab::Proposals : currentTab);
    resized();
}

void PrismQAudioProcessorEditor::showHistory()
{
    auto& undo = processor.getUndoManager();
    const auto undos = undo.getUndoDescriptions(); // la más reciente primero
    const auto redos = undo.getRedoDescriptions();
    juce::PopupMenu m;
    if (undos.isEmpty() && redos.isEmpty())
        m.addItem (theme::ui ("Sin cambios todavía"), false, false, [] {});
    for (int i = redos.size() - 1; i >= 0; --i)
        m.addItem (theme::ui ("↷ ") + redos[i], [this, i] { for (int k = 0; k <= i; ++k) processor.getUndoManager().redo(); });
    if (! redos.isEmpty()) m.addSeparator();
    m.addItem (theme::ui ("● Estado actual"), false, true, [] {});
    for (int i = 0; i < undos.size() && i < 40; ++i)
        m.addItem (theme::ui ("↶ ") + undos[i], [this, i] { for (int k = 0; k <= i; ++k) processor.getUndoManager().undo(); });
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&historyButton));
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
        if (code == '4' && props.getActiveCandidate() >= 0)
        {
            props.listen (props.getListening() == prism::CompareSlots::kCurrent ? prism::CompareSlots::kOff : prism::CompareSlots::kCurrent);
            return true;
        }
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
        if (k == juce::KeyPress::returnKey && props.getListening() >= 1 && props.getListening() <= 3)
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

    // Cabecera adaptable: anchos preferidos que se reducen proporcionalmente si la ventana es estrecha
    // (tamaño mínimo 1000 px); el texto de estado solo ocupa lo que sobra.
    const bool simpleMode = isSimpleMode();
    struct Item { juce::Component* c; int w; int gapAfter; };
    std::vector<Item> left {
        { &analyzeButton, 170, 8 }, { &instrumentChip, 180, 0 }, { &undoButton, 64, 6 }, { &redoButton, 64, 6 } };
    if (! simpleMode) left.push_back ({ &historyButton, 96, 16 });
    else left.back().gapAfter = 16;
    if (! simpleMode) left.push_back ({ &phaseBox, 130, 10 });
    left.push_back ({ &autoGainButton, 100, 6 });
    left.push_back ({ &originalButton, 96, 0 });
    const int modeW = 96, statusMin = 120;
    int needed = modeW + 8;
    for (const auto& it : left) needed += it.w + it.gapAfter;
    const float k = juce::jlimit (0.62f, 1.0f, (float) (header.getWidth() - statusMin) / (float) needed);
    for (const auto& it : left)
    {
        auto area = header.removeFromLeft (juce::roundToInt (it.w * k));
        it.c->setBounds (it.c == &phaseBox ? area.reduced (0, 2) : area);
        header.removeFromLeft (juce::roundToInt (it.gapAfter * k));
    }
    modeButton.setBounds (header.removeFromRight (juce::roundToInt (modeW * k)));
    header.removeFromRight (8);
    statusLabel.setBounds (header.reduced (8, 0));
    statusLabel.setVisible (header.getWidth() > 60);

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
