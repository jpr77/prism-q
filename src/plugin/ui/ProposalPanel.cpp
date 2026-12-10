#include "ProposalPanel.h"

namespace prism
{
using namespace analysis;

namespace
{
    juce::String U (const std::string& s) { return juce::String::fromUTF8 (s.c_str()); }
    juce::String dB (double v) { return (v >= 0 ? "+" : "") + juce::String (v, 1).replaceCharacter ('.', ',') + " dB"; }
} // namespace

ProposalPanel::ProposalPanel (ProposalController& p, AnalysisController& a) : proposals (p), analysis (a)
{
    originalButton.setClickingTogglesState (false);
    originalButton.setTooltip (theme::ui ("Escucha la señal sin procesar (tecla 0). Las propuestas suenan a su misma sonoridad."));
    originalButton.onClick = [this]
    { proposals.listen (proposals.getListening() == CompareSlots::kOriginal ? CompareSlots::kOff : CompareSlots::kOriginal); };
    blindButton.setClickingTogglesState (false);
    blindButton.setTooltip (theme::ui ("Comparación a ciegas: las propuestas se barajan como 1, 2 y 3 y no se ven sus curvas "
                                       "hasta que eliges una. Las elecciones se guardan en el proyecto."));
    blindButton.onClick = [this] { proposals.setBlind (! proposals.isBlind()); };
    applyButton.setTooltip (theme::ui ("Copia la propuesta que estás escuchando a las bandas (se puede deshacer con Ctrl+Z). "
                                       "Después puedes ajustar la intensidad o editar cada banda."));
    applyButton.onClick = [this]
    {
        if (proposals.getListening() >= 1) proposals.apply (proposals.getListening());
    };
    yoursButton.setTooltip (theme::ui ("Escucha tus bandas actuales a la misma sonoridad que el original y las propuestas, "
                                       "para compararlas con la propuesta sin tus cambios (tecla 4)."));
    yoursButton.onClick = [this]
    { proposals.listen (proposals.getListening() == CompareSlots::kCurrent ? CompareSlots::kOff : CompareSlots::kCurrent); };
    restoreButton.setTooltip (theme::ui ("Devuelve todas las bandas (salvo las bloqueadas) a la propuesta aplicada. Se puede deshacer."));
    restoreButton.onClick = [this] { proposals.restoreAll(); };
    status.setFont (theme::font (12.0f));
    status.setMinimumHorizontalScale (0.75f);
    status.setColour (juce::Label::textColourId, theme::textDim);
    for (juce::Component* c : { (juce::Component*) &originalButton, (juce::Component*) &blindButton,
                                (juce::Component*) &applyButton, (juce::Component*) &status, (juce::Component*) &yoursButton,
                                (juce::Component*) &restoreButton })
        addAndMakeVisible (c);
    refresh();
}

juce::String ProposalPanel::cardTitle (int slot, const CandidateSet& set) const
{
    const int c = proposals.candidateForDisplay (slot);
    if (proposals.isBlind() && ! proposals.isRevealed())
        return juce::String (slot);
    const auto& cand = set.candidates[(size_t) c];
    return (proposals.isBlind() ? juce::String (slot) + " = " : juce::String()) + U (cand.key) + " · " + U (cand.name);
}

void ProposalPanel::refresh()
{
    const auto set = proposals.getSet();
    const int listening = proposals.getListening();
    const bool ready = set != nullptr;
    originalButton.setEnabled (ready);
    blindButton.setEnabled (ready);
    originalButton.setToggleState (listening == CompareSlots::kOriginal, juce::dontSendNotification);
    blindButton.setToggleState (proposals.isBlind(), juce::dontSendNotification);
    const bool modified = proposals.isModified();
    yoursButton.setVisible (ready && proposals.getActiveCandidate() >= 0);
    yoursButton.setToggleState (listening == CompareSlots::kCurrent, juce::dontSendNotification);
    restoreButton.setVisible (modified);
    restoreButton.setButtonText ("RESTAURAR " + proposals.getAppliedKey());
    applyButton.setEnabled (ready && listening >= 1 && listening <= 3);
    if (ready && listening >= 1 && listening <= 3)
        applyButton.setButtonText (proposals.isBlind() && ! proposals.isRevealed() ? theme::ui ("ELEGIR ") + juce::String (listening)
                                                                                    : "APLICAR " + U (set->candidates[(size_t) proposals.candidateForDisplay (listening)].key));
    else
        applyButton.setButtonText ("APLICAR");

    juce::String s;
    if (! ready)
        s = {};
    else if (listening == CompareSlots::kOriginal)
        s = theme::ui ("Escuchando el ORIGINAL (sin procesar).");
    else if (listening == CompareSlots::kCurrent)
        s = theme::ui ("Escuchando TU VERSIÓN (bandas actuales) a igual sonoridad (compensación ") + dB (proposals.matchGainDbFor (listening)) + ").";
    else if (listening >= 1)
    {
        const float g = proposals.matchGainDbFor (listening);
        s = theme::ui ("Escuchando ") + cardTitle (listening, *set) + theme::ui (" a igual sonoridad (compensación ") + dB (g) + ").";
    }
    else
        s = theme::ui ("Pulsa una tarjeta (o 1, 2, 3) para escucharla; 0 = Original. Nada cambia hasta que aplicas.");
    if (ready && proposals.isBlind())
    {
        const auto v = proposals.getBlindVotes();
        s << theme::ui ("   Elecciones a ciegas: A ") << v[0] << " · B " << v[1] << " · C " << v[2];
    }
    status.setText (s, juce::dontSendNotification);
    repaint();
}

void ProposalPanel::resized()
{
    auto r = getLocalBounds().reduced (12, 6);
    auto top = r.removeFromTop (26);
    originalButton.setBounds (top.removeFromLeft (96));
    top.removeFromLeft (6);
    blindButton.setBounds (top.removeFromLeft (96));
    top.removeFromLeft (6);
    yoursButton.setBounds (top.removeFromLeft (110));
    top.removeFromLeft (6);
    restoreButton.setBounds (top.removeFromLeft (120));
    applyButton.setBounds (top.removeFromRight (120));
    top.removeFromRight (8);
    status.setBounds (top.reduced (8, 0));
    r.removeFromTop (6);
    footer = r.removeFromBottom (14);
    r.removeFromBottom (4);
    const int gap = 10;
    const int w = (r.getWidth() - 2 * gap) / 3;
    for (int i = 0; i < 3; ++i)
        cards[(size_t) i] = juce::Rectangle<int> (r.getX() + i * (w + gap), r.getY(), w, r.getHeight());
}

void ProposalPanel::paint (juce::Graphics& g)
{
    g.setColour (theme::panel);
    g.fillRoundedRectangle (getLocalBounds().toFloat().reduced (1.0f), 8.0f);
    const auto set = proposals.getSet();
    if (! set)
    {
        paintEmpty (g, cards[0].getUnion (cards[2]));
        return;
    }
    for (int i = 0; i < 3; ++i)
        paintCard (g, cards[(size_t) i], i + 1, *set);

    g.setColour (theme::textFaint);
    g.setFont (theme::font (10.5f));
    juce::String foot = theme::ui ("Curvas calculadas por optimización numérica a partir del análisis. Las intenciones por instrumento son reglas "
                                   "escritas que se adaptan a la grabación, no un modelo entrenado.");
    if (set->minDistanceDb < 0.5)
        foot = theme::ui ("Dos propuestas son casi iguales: la señal necesita poca corrección. ") + foot;
    if (set->conservative)
        foot = theme::ui ("Confianza baja en el instrumento: propuestas prudentes y genéricas (corrígelo en ANÁLISIS si lo sabes). ") + foot;
    g.drawFittedText (foot, footer, juce::Justification::centredLeft, 1, 0.9f);
}

void ProposalPanel::paintEmpty (juce::Graphics& g, juce::Rectangle<int> r)
{
    using P = AnalysisController::Phase;
    juce::String text;
    if (proposals.isGenerating()) text = theme::ui ("Calculando las tres propuestas…");
    else if (analysis.getPhase() == P::Listening || analysis.getPhase() == P::Analyzing) text = theme::ui ("Analizando: las propuestas aparecerán al terminar.");
    else text = theme::ui ("Pulsa ANALYZE y reproduce la pista: PRISM Q propondrá tres ecualizaciones distintas para comparar.");
    g.setColour (theme::textDim);
    g.setFont (theme::font (14.0f));
    g.drawFittedText (text, r.reduced (20), juce::Justification::centred, 3);
}

void ProposalPanel::paintCard (juce::Graphics& g, juce::Rectangle<int> r, int slot, const CandidateSet& set)
{
    const int c = proposals.candidateForDisplay (slot);
    const auto& cand = set.candidates[(size_t) c];
    const bool hidden = proposals.isBlind() && ! proposals.isRevealed();
    const bool active = proposals.getListening() == slot;
    const auto rf = r.toFloat();

    g.setColour (active ? theme::panelRaised.brighter (0.06f) : theme::panelRaised);
    g.fillRoundedRectangle (rf, 8.0f);
    if (active)
    {
        g.setGradientFill (theme::horizontalGradient (rf));
        g.drawRoundedRectangle (rf.reduced (1.0f), 8.0f, 2.0f);
    }
    else
    {
        g.setColour (hoveredCard == slot - 1 ? theme::gridStrong.brighter (0.2f) : theme::outline);
        g.drawRoundedRectangle (rf.reduced (0.5f), 8.0f, 1.0f);
    }

    auto in = r.reduced (12, 8);
    auto head = in.removeFromTop (24);
    g.setFont (theme::font (19.0f, true));
    const juce::String letter = hidden ? juce::String (slot) : U (cand.key);
    g.setGradientFill (theme::horizontalGradient (head.toFloat().withWidth (24.0f)));
    g.drawText (letter, head.removeFromLeft (24), juce::Justification::centredLeft);
    g.setColour (theme::text);
    g.setFont (theme::font (15.0f, true));
    g.drawText (hidden ? theme::ui ("Propuesta oculta") : cardTitle (slot, set).fromFirstOccurrenceOf (U (cand.key) + " · ", false, false)
                                                          .upToFirstOccurrenceOf ("\n", false, false),
                head, juce::Justification::centredLeft, true);
    if (hidden)
    {
        g.setColour (theme::textDim);
        g.setFont (theme::font (12.5f));
        g.drawFittedText (theme::ui ("Escúchala sin ver la curva. Al elegir una se revela cuál es."), in.removeFromTop (40),
                          juce::Justification::topLeft, 3);
        return;
    }

    if (proposals.getActiveCandidate() == c || proposals.hasCustomVersion (c))
    {
        // Indicador discreto: aplicada / modificada / versión personalizada guardada
        juce::String badge = proposals.getActiveCandidate() == c ? (proposals.isModified() ? theme::ui ("APLICADA · MODIFICADA") : theme::ui ("APLICADA"))
                                                                  : theme::ui ("PERSONALIZADA");
        g.setFont (theme::font (10.0f, true));
        const float w = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), badge) + 12.0f;
        auto br = juce::Rectangle<float> ((float) r.getRight() - w - 10.0f, (float) r.getY() + 10.0f, w, 16.0f);
        g.setColour (theme::violet.withAlpha (0.25f));
        g.fillRoundedRectangle (br, 8.0f);
        g.setColour (theme::text);
        g.drawText (badge, br, juce::Justification::centred);
    }
    g.setColour (theme::textDim);
    g.setFont (theme::font (12.0f));
    g.drawFittedText (U (cand.tagline), in.removeFromTop (16), juce::Justification::topLeft, 1, 0.9f);
    in.removeFromTop (2);
    // Por qué: explicaciones derivadas del análisis y de lo que la curva hace (Fase 5); si no hay, las bandas
    juce::String why;
    for (size_t i = 0; i < cand.reasons.size() && i < 3; ++i) why << (i ? "  ·  " : "") << U (cand.reasons[i]);
    g.setColour (theme::text.withAlpha (0.9f));
    g.setFont (theme::font (12.0f));
    g.drawFittedText (why.isEmpty() ? U (cand.description) : why, in.removeFromTop (32), juce::Justification::topLeft, 2, 0.85f);
    in.removeFromTop (4);

    // Miniatura de la curva (se omite si la tarjeta es estrecha: las puntuaciones tienen prioridad)
    const bool showThumb = r.getWidth() >= 270;
    auto thumb = showThumb ? in.removeFromRight (juce::jmin (150, in.getWidth() / 2)).toFloat() : juce::Rectangle<float>();
    if (showThumb) in.removeFromRight (8);
    if (showThumb)
    {
        g.setColour (theme::background.withAlpha (0.6f));
        g.fillRoundedRectangle (thumb, 4.0f);
        g.setColour (theme::grid);
        g.drawHorizontalLine ((int) thumb.getCentreY(), thumb.getX(), thumb.getRight());
    }
    if (showThumb && ! set.freqs.empty())
    {
        juce::Path p;
        const double l0 = std::log (20.0), l1 = std::log (20000.0);
        for (size_t i = 0; i < set.freqs.size(); ++i)
        {
            const float x = thumb.getX() + thumb.getWidth() * (float) ((std::log (set.freqs[i]) - l0) / (l1 - l0));
            const float y = thumb.getCentreY() - (float) juce::jlimit (-12.0, 12.0, cand.curveDb[i]) / 12.0f * thumb.getHeight() * 0.45f;
            i == 0 ? p.startNewSubPath (x, y) : p.lineTo (x, y);
        }
        g.setGradientFill (theme::horizontalGradient (thumb));
        g.strokePath (p, juce::PathStrokeType (1.6f));
    }

    // Puntuaciones
    const std::array<std::pair<const char*, double>, 4> scores { { { "Claridad", cand.scores.clarity },
                                                                   { "Naturalidad", cand.scores.naturalness },
                                                                   { "Equilibrio", cand.scores.balance },
                                                                   { "Transientes", cand.scores.transients } } };
    auto foot = in.removeFromBottom (14);
    const int rowH = juce::jmax (12, juce::jmin (16, in.getHeight() / 2));
    for (int i = 0; i < 4; ++i)
    {
        const auto& [name, v] = scores[(size_t) i];
        auto cell = juce::Rectangle<int> (in.getX() + (i % 2) * (in.getWidth() / 2), in.getY() + (i / 2) * rowH,
                                          in.getWidth() / 2 - 6, rowH);
        g.setColour (theme::textDim);
        g.setFont (theme::font (11.0f));
        g.drawText (theme::ui (name), cell.removeFromTop (rowH - 4), juce::Justification::bottomLeft);
        auto bar = cell.toFloat().withHeight (3.0f);
        g.setColour (theme::grid);
        g.fillRoundedRectangle (bar, 1.5f);
        g.setGradientFill (theme::horizontalGradient (bar));
        g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * (float) juce::jlimit (0.0, 1.0, v)), 1.5f);
    }
    g.setColour (theme::textFaint);
    g.setFont (theme::font (10.5f));
    g.drawText (juce::String (cand.numBands) + (cand.numBands == 1 ? " banda" : " bandas") + theme::ui (" · sonoridad ")
                    + dB (cand.loudnessChangeDb),
                foot, juce::Justification::bottomLeft, true);
}

void ProposalPanel::mouseUp (const juce::MouseEvent& e)
{
    if (! proposals.getSet()) return;
    for (int i = 0; i < 3; ++i)
        if (cards[(size_t) i].contains (e.getPosition()))
        {
            proposals.listen (proposals.getListening() == i + 1 ? CompareSlots::kOff : i + 1);
            return;
        }
}

void ProposalPanel::mouseMove (const juce::MouseEvent& e)
{
    int h = -1;
    for (int i = 0; i < 3; ++i)
        if (cards[(size_t) i].contains (e.getPosition())) h = i;
    if (h != hoveredCard)
    {
        hoveredCard = h;
        setMouseCursor (h >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
        repaint();
    }
}

void ProposalPanel::mouseExit (const juce::MouseEvent&)
{
    hoveredCard = -1;
    repaint();
}

} // namespace prism
