#include "AnalysisPanel.h"

namespace prism
{
using namespace analysis;

namespace
{
    juce::String U (const char* s) { return juce::String::fromUTF8 (s); }
    juce::String fmtDb (double v, int dec, const char* unit)
    {
        if (v <= -140.0) return juce::String::fromUTF8 ("—");
        return (dec == 0 ? juce::String (juce::roundToInt (v)) : juce::String (v, dec)) + " " + unit;
    }
    juce::Colour severityColour (double s)
    {
        return s >= 0.66 ? theme::warning : (s >= 0.33 ? theme::violet : theme::turquoise);
    }
} // namespace

AnalysisPanel::AnalysisPanel (AnalysisController& c) : controller (c)
{
    correction.setTooltip (U ("Si la detección no es correcta, elige el instrumento real. Los indicadores se recalculan."));
    correction.onChange = [this]
    {
        if (updatingCombo) return;
        const int id = correction.getSelectedId();
        if (id == 1) controller.setOverride (std::nullopt);
        else if (id >= 2) controller.setOverride ((Instrument) (id - 2));
    };
    addAndMakeVisible (correction);
    refresh();
}

void AnalysisPanel::refresh()
{
    const auto s = controller.getSummary();
    const bool show = s != nullptr && controller.getPhase() != AnalysisController::Phase::Listening
                      && controller.getPhase() != AnalysisController::Phase::Analyzing;
    correction.setVisible (show);
    if (s)
    {
        updatingCombo = true;
        correction.clear (juce::dontSendNotification);
        correction.addItem (U ("Automático: ") + U (instrumentName (s->detected)), 1);
        correction.addSeparator();
        for (int i = 0; i < kNumInstruments - 1; ++i)
            correction.addItem (U (instrumentName ((Instrument) i)), i + 2);
        correction.setSelectedId (s->userOverride ? (int) *s->userOverride + 2 : 1, juce::dontSendNotification);
        updatingCombo = false;
    }
    repaint();
}

void AnalysisPanel::resized()
{
    auto r = getLocalBounds().reduced (16, 10);
    footer = r.removeFromBottom (16);
    colInstrument = r.removeFromLeft (juce::jmin (270, r.getWidth() / 3));
    r.removeFromLeft (14);
    colMetrics = r.removeFromLeft (juce::jmin (300, r.getWidth() / 2));
    r.removeFromLeft (14);
    colFindings = r;
    auto comboArea = colInstrument;
    correction.setBounds (comboArea.removeFromBottom (26).withWidth (juce::jmin (220, comboArea.getWidth())));
}

void AnalysisPanel::paint (juce::Graphics& g)
{
    g.setColour (theme::panel);
    g.fillRoundedRectangle (getLocalBounds().toFloat().reduced (2.0f), 10.0f);

    const auto phase = controller.getPhase();
    const auto s = controller.getSummary();

    if (phase == AnalysisController::Phase::Listening || phase == AnalysisController::Phase::Analyzing || s == nullptr)
    {
        auto area = getLocalBounds().reduced (24, 16);
        g.setColour (theme::text);
        g.setFont (theme::font (15.0f, true));
        juce::String title = phase == AnalysisController::Phase::Listening ? U ("ESCUCHANDO")
                           : phase == AnalysisController::Phase::Analyzing ? U ("ANALIZANDO")
                           : phase == AnalysisController::Phase::Error ? U ("NO SE PUDO ANALIZAR")
                                                                        : U ("ANÁLISIS INTELIGENTE");
        g.drawText (title, area.removeFromTop (22), juce::Justification::centredLeft);
        g.setColour (phase == AnalysisController::Phase::Error ? theme::warning : theme::textDim);
        g.setFont (theme::font (13.0f));
        const auto msg = controller.getMessage().isNotEmpty() && phase != AnalysisController::Phase::Idle
                             ? controller.getMessage()
                             : U ("Pulsa ANALYZE mientras suena la pista. PRISM Q escucha hasta 15 s de señal y analiza "
                                  "el espectro, la dinámica, la sonoridad, el estéreo, las resonancias y el instrumento. "
                                  "Todo se calcula en tu equipo, sin conexión.");
        g.drawFittedText (msg, area.removeFromTop (40), juce::Justification::topLeft, 3);
        if (phase == AnalysisController::Phase::Listening || phase == AnalysisController::Phase::Analyzing)
        {
            auto bar = area.removeFromTop (8).toFloat().withWidth (juce::jmin (420.0f, (float) area.getWidth()));
            g.setColour (theme::panelRaised);
            g.fillRoundedRectangle (bar, 4.0f);
            const double p = phase == AnalysisController::Phase::Listening
                                 ? controller.listenedSeconds() / AnalysisRecorder::kTargetActiveSeconds
                                 : 0.5 + 0.5 * std::sin (juce::Time::getMillisecondCounterHiRes() * 0.004);
            g.setGradientFill (theme::horizontalGradient (bar));
            g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * (float) juce::jlimit (0.03, 1.0, p)), 4.0f);
        }
        return;
    }

    // --- Columna 1: instrumento
    {
        auto r = colInstrument;
        g.setColour (theme::textDim);
        g.setFont (theme::font (11.0f, true));
        g.drawText (U ("INSTRUMENTO DETECTADO"), r.removeFromTop (16), juce::Justification::centredLeft);
        g.setColour (theme::text);
        g.setFont (theme::font (21.0f, true));
        g.drawText (U (instrumentName (s->effective())), r.removeFromTop (28), juce::Justification::centredLeft);
        auto bar = r.removeFromTop (8).toFloat().withWidth (juce::jmin (200.0f, (float) r.getWidth()));
        g.setColour (theme::panelRaised);
        g.fillRoundedRectangle (bar, 4.0f);
        if (! s->userOverride)
        {
            g.setGradientFill (theme::horizontalGradient (bar));
            g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * (float) juce::jlimit (0.02, 1.0, s->confidence)), 4.0f);
        }
        r.removeFromTop (3);
        g.setColour (theme::textDim);
        g.setFont (theme::font (12.0f));
        juce::String conf;
        if (s->userOverride) conf = U ("Corregido manualmente");
        else
        {
            conf = U ("Confianza ") + juce::String (juce::roundToInt (100.0 * s->confidence)) + " %";
            if (s->confidence < 0.5) conf += U (" · baja: revisa o corrige");
        }
        g.drawText (conf, r.removeFromTop (16), juce::Justification::centredLeft);
        juce::String alt = U ("Alternativas: ");
        for (size_t i = 1; i < s->alternatives.size() && i < 3; ++i)
            alt << U (instrumentName (s->alternatives[i].first)) << " " << juce::roundToInt (100.0 * s->alternatives[i].second) << " %"
                << (i + 1 < 3 ? "  ·  " : "");
        g.setColour (theme::textFaint);
        g.setFont (theme::font (11.5f));
        g.drawText (alt, r.removeFromTop (16), juce::Justification::centredLeft, true);
    }

    paintMetrics (g, colMetrics, *s);
    paintFindings (g, colFindings, *s);

    juce::String tagsText = U ("IA local: musicnn MTT_vgg + descriptores acústicos · etiquetas: ");
    for (size_t i = 0; i < s->tags.size() && i < 5; ++i)
        tagsText << s->tags[i].first << " " << juce::String (s->tags[i].second, 2) << (i + 1 < 5 ? ", " : "");
    g.setColour (theme::textFaint);
    g.setFont (theme::font (11.0f));
    g.drawText (tagsText, footer, juce::Justification::centredLeft, true);
}

void AnalysisPanel::paintMetrics (juce::Graphics& g, juce::Rectangle<int> r, const AnalysisSummary& s)
{
    g.setColour (theme::textDim);
    g.setFont (theme::font (11.0f, true));
    g.drawText (U ("MEDIDAS"), r.removeFromTop (16), juce::Justification::centredLeft);
    const std::pair<juce::String, juce::String> items[] = {
        { U ("Sonoridad"), fmtDb (s.lufs, 1, "LUFS") },
        { U ("Rango (LRA)"), juce::String (s.lra, 1) + " LU" },
        { U ("Pico"), fmtDb (s.peakDbfs, 1, "dBFS") },
        { U ("Factor de cresta"), juce::String (s.crestDb, 1) + " dB" },
        { U ("Estéreo"), s.stereo ? U ("corr ") + juce::String (s.correlation, 2) + U (" · S/M ") + juce::String (s.width, 2) : U ("mono") },
        { U ("Ruido de fondo"), fmtDb (s.noiseFloor, 0, "dBFS") },
        { U ("Tono (f0)"), s.medianF0 > 0 ? juce::String (juce::roundToInt (s.medianF0)) + " Hz" : U ("sin tono definido") },
        { U ("Analizado"), juce::String (s.durationSec, 1) + " s" },
    };
    const int rowH = juce::jmax (14, r.getHeight() / 4);
    const int colW = r.getWidth() / 2;
    g.setFont (theme::font (12.0f));
    for (int i = 0; i < 8; ++i)
    {
        auto cell = juce::Rectangle<int> (r.getX() + (i / 4) * colW, r.getY() + (i % 4) * rowH, colW - 8, rowH);
        g.setColour (theme::textFaint);
        g.setFont (theme::font (10.5f));
        g.drawText (items[i].first, cell.removeFromTop (rowH / 2 - 1), juce::Justification::bottomLeft);
        g.setColour (theme::text);
        g.setFont (theme::font (12.5f));
        g.drawText (items[i].second, cell, juce::Justification::topLeft);
    }
}

void AnalysisPanel::paintFindings (juce::Graphics& g, juce::Rectangle<int> r, const AnalysisSummary& s)
{
    g.setColour (theme::textDim);
    g.setFont (theme::font (11.0f, true));
    g.drawText (U ("INDICADORES"), r.removeFromTop (16), juce::Justification::centredLeft);
    g.setFont (theme::font (12.5f));
    int shown = 0;
    for (const auto& f : s.findings)
    {
        if (f.severity < 0.15 || r.getHeight() < 16) continue;
        auto row = r.removeFromTop (juce::jmin (34, juce::jmax (18, r.getHeight() / 4)));
        g.setColour (severityColour (f.severity));
        g.fillEllipse ((float) row.getX(), (float) row.getY() + 5.0f, 8.0f, 8.0f);
        g.setColour (theme::text);
        g.drawFittedText (juce::String::fromUTF8 (f.text.c_str()), row.withTrimmedLeft (16), juce::Justification::topLeft, 2, 0.9f);
        ++shown;
    }
    if (shown == 0)
    {
        g.setColour (theme::textDim);
        g.drawFittedText (U ("Sin problemas relevantes: el balance tonal, las resonancias, el ruido y la dinámica están dentro de lo esperable para este material."),
                          r, juce::Justification::topLeft, 3);
    }
}
} // namespace prism
