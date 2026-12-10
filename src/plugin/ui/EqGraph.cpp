#include "EqGraph.h"

#include <cmath>
#include <cstring>

namespace prism
{
namespace
{
    constexpr float kMinF = 20.0f, kMaxF = 20000.0f;
    constexpr float kSpecTop = 6.0f, kSpecBottom = -96.0f;
    constexpr float kNodeRadius = 7.0f;

    bool sameBands (const BandArray& a, const BandArray& b)
    {
        for (size_t i = 0; i < a.size(); ++i)
        {
            const auto& x = a[i];
            const auto& y = b[i];
            if (x.enabled != y.enabled || x.type != y.type || x.freqHz != y.freqHz || x.gainDb != y.gainDb
                || x.q != y.q || x.slope != y.slope || x.placement != y.placement)
                return false;
        }
        return true;
    }

    juce::String formatFreq (float f)
    {
        return f >= 1000.0f ? juce::String (f / 1000.0f, f >= 10000.0f ? 1 : 2) + " kHz" : juce::String (juce::roundToInt (f)) + " Hz";
    }
} // namespace

EqGraph::EqGraph (PrismQAudioProcessor& p) : processor (p), state (p.getState())
{
    setOpaque (true);
    startTimerHz (60);
}

EqGraph::~EqGraph() { stopTimer(); }

float EqGraph::xForFreq (float f) const noexcept
{
    return plot.getX() + plot.getWidth() * std::log (f / kMinF) / std::log (kMaxF / kMinF);
}
float EqGraph::freqForX (float x) const noexcept
{
    return kMinF * std::pow (kMaxF / kMinF, (x - plot.getX()) / plot.getWidth());
}
float EqGraph::yForDb (float db) const noexcept { return plot.getCentreY() - db / dbRange * plot.getHeight() * 0.5f; }
float EqGraph::dbForY (float y) const noexcept { return (plot.getCentreY() - y) / (plot.getHeight() * 0.5f) * dbRange; }
float EqGraph::yForSpectrumDb (float db) const noexcept
{
    return juce::jmap (juce::jlimit (kSpecBottom, kSpecTop, db), kSpecBottom, kSpecTop, plot.getBottom(), plot.getY());
}

float EqGraph::getParam (int band, const char* field) const
{
    return state.getRawParameterValue (params::bandId (band, field))->load();
}

void EqGraph::setParam (int band, const char* field, float value)
{
    if (auto* p = state.getParameter (params::bandId (band, field)))
        p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void EqGraph::beginGesture (int band)
{
    for (auto* f : { "freq", "gain" })
        if (auto* p = state.getParameter (params::bandId (band, f)))
            p->beginChangeGesture();
}

void EqGraph::endGesture (int band)
{
    for (auto* f : { "freq", "gain" })
        if (auto* p = state.getParameter (params::bandId (band, f)))
            p->endChangeGesture();
}

void EqGraph::setSelectedBand (int b)
{
    if (selected == b)
        return;
    selected = b;
    if (onSelectionChanged)
        onSelectionChanged (b);
    repaint();
}

juce::Point<float> EqGraph::nodePosition (int band) const
{
    const auto& p = bands[(size_t) band];
    const float x = xForFreq (juce::jlimit (kMinF, kMaxF, (float) p.freqHz));
    const float db = typeHasGain (p.type) ? (float) p.gainDb : 0.0f;
    return { x, yForDb (juce::jlimit (-dbRange, dbRange, db)) };
}

int EqGraph::hitTestNode (juce::Point<float> pt) const
{
    int best = -1;
    float bestD = kNodeRadius * 2.0f;
    for (int b = 0; b < kMaxBands; ++b)
    {
        if (! bands[(size_t) b].enabled)
            continue;
        const float d = nodePosition (b).getDistanceFrom (pt);
        if (d < bestD)
        {
            bestD = d;
            best = b;
        }
    }
    return best;
}

void EqGraph::resized()
{
    plot = getLocalBounds().toFloat().reduced (8.0f).withTrimmedLeft (30.0f).withTrimmedBottom (18.0f);
    curvesDirty = true;
    refreshModel();
}

void EqGraph::refreshModel()
{
    BandArray now {};
    for (int b = 0; b < kMaxBands; ++b)
    {
        auto& p = now[(size_t) b];
        p.enabled = getParam (b, "on") > 0.5f;
        p.type = (FilterType) (int) getParam (b, "type");
        p.freqHz = getParam (b, "freq");
        p.gainDb = getParam (b, "gain");
        p.q = getParam (b, "q");
        p.slope = (int) getParam (b, "slope");
        p.placement = (Placement) (int) getParam (b, "place");
    }
    const double intensity = state.getRawParameterValue (params::kIntensity)->load() / 100.0;
    if (sameBands (now, bands) && intensity == lastIntensity && ! curvesDirty)
        return;
    bands = now;
    lastIntensity = intensity;
    curvesDirty = true;
    model.set (bands, intensity, juce::jmax (44100.0, processor.getAnalyzer().getSampleRate()));
}

void EqGraph::timerCallback()
{
    auto& analyzer = processor.getAnalyzer();
    analyzer.update();

    const int w = juce::jmax (1, (int) plot.getWidth());
    preLevels.resize ((size_t) w);
    postLevels.resize ((size_t) w);
    for (int i = 0; i < w; ++i)
    {
        const float f = freqForX (plot.getX() + (float) i);
        preLevels[(size_t) i] = analyzer.levelPreDb (f);
        postLevels[(size_t) i] = analyzer.levelPostDb (f);
    }
    refreshModel();
    repaint();
}

//==============================================================================
void EqGraph::paint (juce::Graphics& g)
{
    g.fillAll (theme::background);
    auto frame = getLocalBounds().toFloat().reduced (2.0f);
    g.setColour (theme::panel);
    g.fillRoundedRectangle (frame, 10.0f);

    drawGrid (g);
    drawSpectrum (g);
    drawAnalysisOverlay (g);
    // Mientras suena una propuesta, la curva de las bandas no es la que se oye: se atenúa.
    const bool comparingCandidate = processor.getCompare().selection() >= 1;
    if (comparingCandidate) g.beginTransparencyLayer (0.3f);
    drawCurves (g);
    drawNodes (g);
    if (comparingCandidate) g.endTransparencyLayer();
    drawProposals (g);
}

void EqGraph::drawProposals (juce::Graphics& g)
{
    auto& props = processor.getProposals();
    const auto set = props.getSet();
    const int listening = props.getListening();
    const bool hidden = props.isBlind() && ! props.isRevealed();
    if (! set || hidden || (! showProposals && listening < 1))
        return;

    const double intensity = processor.getState().getRawParameterValue (params::kIntensity)->load() / 100.0;
    if (set != proposalSet || intensity != proposalIntensity || plot != proposalPlot || dbRange != proposalRange)
    {
        proposalSet = set;
        proposalIntensity = intensity;
        proposalPlot = plot;
        proposalRange = dbRange;
        const double fs = processor.getSampleRate() > 0 ? processor.getSampleRate() : 48000.0;
        std::vector<double> xs, fr;
        for (float x = 0.0f; x <= plot.getWidth(); x += 2.0f)
        {
            xs.push_back (plot.getX() + x);
            fr.push_back (freqForX (plot.getX() + x));
        }
        for (size_t k = 0; k < 3; ++k)
        {
            std::vector<BandParams> bands;
            for (const auto& b : set->candidates[k].bands)
                if (b.enabled) bands.push_back (b);
            const auto db = analysis::responseDb (bands, fr, fs, intensity);
            auto& p = proposalPaths[k];
            p.clear();
            for (size_t i = 0; i < xs.size(); ++i)
            {
                const float y = yForDb (juce::jlimit (-dbRange * 1.5f, dbRange * 1.5f, (float) db[i]));
                i == 0 ? p.startNewSubPath ((float) xs[i], y) : p.lineTo ((float) xs[i], y);
            }
        }
    }

    const int activeCandidate = listening >= 1 ? props.candidateForDisplay (listening) : -1;
    g.saveState();
    g.reduceClipRegion (plot.toNearestInt());
    for (int k = 0; k < 3; ++k)
    {
        if (k == activeCandidate) continue;
        if (! showProposals) continue;
        juce::Path dashed;
        const float dashes[] { 5.0f, 4.0f };
        juce::PathStrokeType (1.3f).createDashedStroke (dashed, proposalPaths[(size_t) k], dashes, 2);
        g.setColour (theme::bandColour (k * 11 + 1).withAlpha (0.55f));
        g.fillPath (dashed);
    }
    if (activeCandidate >= 0)
    {
        g.setGradientFill (theme::horizontalGradient (plot));
        g.strokePath (proposalPaths[(size_t) activeCandidate], juce::PathStrokeType (3.0f));
    }
    // Etiquetas al final de cada curva
    g.setFont (theme::font (12.0f, true));
    for (int k = 0; k < 3; ++k)
    {
        if (! showProposals && k != activeCandidate) continue;
        // Etiqueta en el punto de mayor corrección de la curva (donde más se distingue)
        juce::Point<float> at;
        float best = -1.0f;
        juce::Path::Iterator it (proposalPaths[(size_t) k]);
        const float zero = yForDb (0.0f);
        while (it.next())
            if (std::abs (it.y1 - zero) > best && it.x1 > plot.getX() + 40.0f && it.x1 < plot.getRight() - 40.0f)
            {
                best = std::abs (it.y1 - zero);
                at = { it.x1, it.y1 };
            }
        const float dy = at.y <= zero ? -18.0f : 4.0f;
        g.setColour (k == activeCandidate ? theme::text : theme::bandColour (k * 11 + 1));
        g.drawText (juce::String::fromUTF8 (set->candidates[(size_t) k].key.c_str()),
                    juce::Rectangle<float> (at.x - 8.0f + (float) (k - 1) * 14.0f, at.y + dy, 16.0f, 14.0f), juce::Justification::centred);
    }
    g.restoreState();
}

void EqGraph::drawGrid (juce::Graphics& g)
{
    g.setFont (theme::font (11.0f));
    for (float f : { 20.0f, 30.0f, 40.0f, 50.0f, 60.0f, 70.0f, 80.0f, 90.0f, 100.0f, 200.0f, 300.0f, 400.0f, 500.0f, 600.0f, 700.0f,
                     800.0f, 900.0f, 1000.0f, 2000.0f, 3000.0f, 4000.0f, 5000.0f, 6000.0f, 7000.0f, 8000.0f, 9000.0f, 10000.0f, 20000.0f })
    {
        const bool major = f == 20.0f || f == 50.0f || f == 100.0f || f == 200.0f || f == 500.0f || f == 1000.0f || f == 2000.0f
                           || f == 5000.0f || f == 10000.0f || f == 20000.0f;
        const float x = xForFreq (f);
        g.setColour (major ? theme::gridStrong : theme::grid);
        g.drawVerticalLine (juce::roundToInt (x), plot.getY(), plot.getBottom());
        if (major)
        {
            g.setColour (theme::textFaint);
            const auto label = f >= 1000.0f ? juce::String ((int) (f / 1000.0f)) + "k" : juce::String ((int) f);
            g.drawText (label, juce::Rectangle<float> (x - 20.0f, plot.getBottom() + 2.0f, 40.0f, 14.0f), juce::Justification::centred);
        }
    }
    const float step = dbRange <= 6.0f ? 1.0f : (dbRange <= 12.0f ? 3.0f : 6.0f);
    for (float db = -dbRange; db <= dbRange + 0.01f; db += step)
    {
        const float y = yForDb (db);
        g.setColour (std::abs (db) < 0.01f ? theme::gridStrong.brighter (0.2f) : theme::grid);
        g.drawHorizontalLine (juce::roundToInt (y), plot.getX(), plot.getRight());
        g.setColour (theme::textFaint);
        g.drawText ((db > 0 ? "+" : "") + juce::String ((int) db), juce::Rectangle<float> (plot.getX() - 32.0f, y - 7.0f, 28.0f, 14.0f),
                    juce::Justification::centredRight);
    }
}

void EqGraph::drawSpectrum (juce::Graphics& g)
{
    if (postLevels.empty())
        return;
    juce::Path post, pre;
    const float x0 = plot.getX();
    post.startNewSubPath (x0, plot.getBottom());
    for (size_t i = 0; i < postLevels.size(); ++i)
    {
        const float x = x0 + (float) i;
        post.lineTo (x, yForSpectrumDb (postLevels[i]));
        const float yp = yForSpectrumDb (preLevels[i]);
        if (i == 0) pre.startNewSubPath (x, yp);
        else pre.lineTo (x, yp);
    }
    post.lineTo (x0 + (float) postLevels.size(), plot.getBottom());
    post.closeSubPath();

    juce::ColourGradient fill (theme::blue.withAlpha (0.22f), 0.0f, plot.getY(), theme::blue.withAlpha (0.02f), 0.0f, plot.getBottom(), false);
    g.setGradientFill (fill);
    g.fillPath (post);
    g.setColour (theme::blue.withAlpha (0.35f));
    g.strokePath (post, juce::PathStrokeType (1.0f));
    g.setColour (theme::textDim.withAlpha (0.35f));
    g.strokePath (pre, juce::PathStrokeType (1.0f));
}

void EqGraph::drawAnalysisOverlay (juce::Graphics& g)
{
    const auto s = processor.getAnalysis().getSummary();
    if (s == nullptr || s->curveFreqs.size() < 4)
        return;
    g.saveState();
    g.reduceClipRegion (plot.toNearestInt());
    // Espectro analizado (largo plazo, 1/6 oct), normalizado para que su máximo quede a -10 dB de la escala
    const float top = *std::max_element (s->curveDb.begin(), s->curveDb.end());
    juce::Path p;
    bool started = false;
    for (size_t i = 0; i < s->curveFreqs.size(); ++i)
    {
        const float f = s->curveFreqs[i];
        if (f < kMinF || f > kMaxF) continue;
        const juce::Point<float> pt (xForFreq (f), yForSpectrumDb (s->curveDb[i] - top - 10.0f));
        if (! started) { p.startNewSubPath (pt); started = true; }
        else p.lineTo (pt);
    }
    g.setColour (theme::violet.withAlpha (0.4f));
    const float dashes[] = { 5.0f, 4.0f };
    juce::Path dashed;
    juce::PathStrokeType (1.4f).createDashedStroke (dashed, p, dashes, 2);
    g.fillPath (dashed);

    // Resonancias detectadas: marcador en la parte superior + línea tenue (etiqueta solo si no se solapa)
    g.setFont (theme::font (11.0f, true));
    float lastLabelEnd = -1e9f;
    for (const auto& r : s->resonances)
    {
        if (r.prominenceDb < 5.0) continue;
        const float x = xForFreq ((float) juce::jlimit (20.0, 20000.0, r.freqHz));
        g.setColour (theme::violet.withAlpha (0.12f));
        g.drawVerticalLine (juce::roundToInt (x), plot.getY() + 14.0f, plot.getBottom());
        juce::Path tri;
        tri.addTriangle (x - 4.0f, plot.getY() + 4.0f, x + 4.0f, plot.getY() + 4.0f, x, plot.getY() + 11.0f);
        g.setColour (theme::violet.withAlpha (0.9f));
        g.fillPath (tri);
        if (x + 6.0f > lastLabelEnd)
        {
            const auto label = r.freqHz >= 1000.0 ? juce::String (r.freqHz / 1000.0, 2) + "k" : juce::String (juce::roundToInt (r.freqHz));
            g.drawText (label, juce::Rectangle<float> (x + 6.0f, plot.getY() + 1.0f, 44.0f, 14.0f), juce::Justification::centredLeft);
            lastLabelEnd = x + 6.0f + juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), label) + 4.0f;
        }
    }
    g.restoreState();
}

void EqGraph::drawCurves (juce::Graphics& g)
{
    const float x0 = plot.getX(), w = plot.getWidth();
    const float zeroY = yForDb (0.0f);
    if (lastRange != dbRange)
    {
        lastRange = dbRange;
        curvesDirty = true;
    }
    if (curvesDirty)
    {
        curvesDirty = false;
        for (int b = 0; b < kMaxBands; ++b)
        {
            auto& p = bandPaths[b];
            p.clear();
            if (! model.isEnabled (b))
                continue;
            p.startNewSubPath (x0, zeroY);
            for (float x = 0.0f; x <= w; x += 2.0f)
            {
                const float db = (float) juce::Decibels::gainToDecibels (model.bandMagnitude (b, freqForX (x0 + x)), -200.0);
                p.lineTo (x0 + x, yForDb (juce::jlimit (-dbRange * 1.5f, dbRange * 1.5f, db)));
            }
            p.lineTo (x0 + w, zeroY);
            p.closeSubPath();
        }
        totalPath.clear();
        for (float x = 0.0f; x <= w; x += 1.0f)
        {
            const float db = (float) juce::Decibels::gainToDecibels (model.totalMagnitude (freqForX (x0 + x)), -200.0);
            const float y = yForDb (juce::jlimit (-dbRange * 1.5f, dbRange * 1.5f, db));
            if (x == 0.0f) totalPath.startNewSubPath (x0, y);
            else totalPath.lineTo (x0 + x, y);
        }
    }

    g.saveState();
    g.reduceClipRegion (plot.toNearestInt());
    for (int b = 0; b < kMaxBands; ++b)
    {
        if (bandPaths[b].isEmpty())
            continue;
        const auto c = theme::bandColour (b);
        g.setColour (c.withAlpha (b == selected ? 0.22f : 0.07f));
        g.fillPath (bandPaths[b]);
        if (b == selected)
        {
            g.setColour (c.withAlpha (0.6f));
            g.strokePath (bandPaths[b], juce::PathStrokeType (1.0f));
        }
    }
    g.setGradientFill (theme::horizontalGradient (plot, 0.18f));
    g.strokePath (totalPath, juce::PathStrokeType (7.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setGradientFill (theme::horizontalGradient (plot));
    g.strokePath (totalPath, juce::PathStrokeType (2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.restoreState();
}

void EqGraph::drawNodes (juce::Graphics& g)
{
    for (int b = 0; b < kMaxBands; ++b)
    {
        if (! bands[(size_t) b].enabled)
            continue;
        const auto pos = nodePosition (b);
        const auto c = theme::bandColour (b);
        const float r = kNodeRadius + (b == hovered || b == dragging ? 1.5f : 0.0f);
        if (b == selected)
        {
            g.setColour (c.withAlpha (0.25f));
            g.fillEllipse (juce::Rectangle<float> (r * 3.2f, r * 3.2f).withCentre (pos));
        }
        g.setColour (c);
        g.fillEllipse (juce::Rectangle<float> (r * 2.0f, r * 2.0f).withCentre (pos));
        g.setColour (b == selected ? juce::Colours::white : theme::background);
        g.drawEllipse (juce::Rectangle<float> (r * 2.0f, r * 2.0f).withCentre (pos), 1.5f);
        g.setColour (theme::background);
        g.setFont (theme::font (10.0f, true));
        g.drawText (juce::String (b + 1), juce::Rectangle<float> (r * 2.0f, r * 2.0f).withCentre (pos), juce::Justification::centred);
    }

    const int info = dragging >= 0 ? dragging : hovered;
    if (info >= 0 && bands[(size_t) info].enabled)
    {
        const auto& p = bands[(size_t) info];
        juce::String txt = formatFreq ((float) p.freqHz);
        if (typeHasGain (p.type))
            txt << "   " << (p.gainDb >= 0 ? "+" : "") << juce::String (p.gainDb, 1) << " dB";
        txt << "   Q " << juce::String (p.q, 2);
        const auto pos = nodePosition (info);
        auto box = juce::Rectangle<float> (150.0f, 22.0f).withCentre ({ pos.x, pos.y - 26.0f });
        box = box.constrainedWithin (plot);
        g.setColour (theme::panelRaised.withAlpha (0.92f));
        g.fillRoundedRectangle (box, 5.0f);
        g.setColour (theme::text);
        g.setFont (theme::font (12.0f));
        g.drawText (txt, box, juce::Justification::centred);
    }
}

//==============================================================================
void EqGraph::mouseMove (const juce::MouseEvent& e)
{
    const int h = hitTestNode (e.position);
    if (h != hovered)
    {
        hovered = h;
        repaint();
    }
}

void EqGraph::mouseExit (const juce::MouseEvent&)
{
    hovered = -1;
    repaint();
}

void EqGraph::mouseDown (const juce::MouseEvent& e)
{
    if (! editable) return;
    const int hit = hitTestNode (e.position);
    if (e.mods.isPopupMenu())
    {
        if (hit >= 0)
        {
            setSelectedBand (hit);
            showBandMenu (hit);
        }
        else
        {
            juce::PopupMenu m;
            for (float r : { 6.0f, 12.0f, 18.0f, 30.0f })
                m.addItem (theme::ui ("Escala ±") + juce::String ((int) r) + " dB", true, dbRange == r, [this, r] { dbRange = r; repaint(); });
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition());
        }
        return;
    }
    setSelectedBand (hit);
    if (hit >= 0)
    {
        processor.getUndoManager().beginNewTransaction ("Mover banda " + juce::String (hit + 1));
        dragging = hit;
        dragStart = e.position;
        dragStartFreq = (float) bands[(size_t) hit].freqHz;
        dragStartGain = (float) bands[(size_t) hit].gainDb;
        beginGesture (hit);
    }
}

void EqGraph::mouseDrag (const juce::MouseEvent& e)
{
    if (! editable) return;
    if (dragging < 0)
        return;
    const float fine = e.mods.isShiftDown() ? 0.2f : 1.0f;
    const auto delta = (e.position - dragStart) * fine;
    const float newX = xForFreq (dragStartFreq) + delta.x;
    setParam (dragging, "freq", juce::jlimit ((float) kMinFreq, (float) kMaxFreq, freqForX (newX)));
    if (typeHasGain (bands[(size_t) dragging].type))
    {
        const float newDb = dragStartGain + (dbForY (yForDb (0.0f) + delta.y));
        setParam (dragging, "gain", juce::jlimit ((float) -kMaxGainDb, (float) kMaxGainDb, newDb));
    }
}

void EqGraph::mouseUp (const juce::MouseEvent&)
{
    if (dragging >= 0)
        endGesture (dragging);
    dragging = -1;
}

void EqGraph::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (! editable) return;
    const int hit = hitTestNode (e.position);
    auto& undo = processor.getUndoManager();
    if (hit >= 0)
    {
        undo.beginNewTransaction ("Eliminar banda " + juce::String (hit + 1));
        setParam (hit, "on", 0.0f);
        setSelectedBand (-1);
        return;
    }
    if (! plot.contains (e.position))
        return;

    int free = -1;
    for (int b = 0; b < kMaxBands && free < 0; ++b)
        if (! bands[(size_t) b].enabled)
            free = b;
    if (free < 0)
        return;

    undo.beginNewTransaction ("Crear banda " + juce::String (free + 1));
    const float f = freqForX (e.position.x);
    FilterType type = FilterType::Bell;
    if (f < 35.0f) type = FilterType::LowCut;
    else if (f > 16000.0f) type = FilterType::HighCut;
    setParam (free, "type", (float) (int) type);
    setParam (free, "freq", f);
    setParam (free, "gain", type == FilterType::Bell ? juce::jlimit (-kMaxGainDb, kMaxGainDb, (double) dbForY (e.position.y)) : 0.0f);
    setParam (free, "q", type == FilterType::Bell ? 1.0f : 0.7071f);
    setParam (free, "slope", type == FilterType::Bell ? 1.0f : 3.0f);
    setParam (free, "place", 0.0f);
    setParam (free, "on", 1.0f);
    setSelectedBand (free);
}

void EqGraph::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    if (! editable) return;
    const int hit = hitTestNode (e.position);
    const int b = hit >= 0 ? hit : selected;
    if (b < 0 || ! bands[(size_t) b].enabled)
        return;
    const float q = getParam (b, "q") * std::pow (1.25f, w.deltaY * (w.isReversed ? -4.0f : 4.0f));
    setParam (b, "q", juce::jlimit ((float) kMinQ, (float) kMaxQ, q));
}

void EqGraph::showBandMenu (int band)
{
    juce::PopupMenu m, types, slopes, places;
    const int curType = (int) getParam (band, "type");
    const int curSlope = (int) getParam (band, "slope");
    const int curPlace = (int) getParam (band, "place");
    auto set = [this, band] (const char* field, float v, const juce::String& what)
    {
        processor.getUndoManager().beginNewTransaction (what);
        setParam (band, field, v);
    };
    const auto typeNames = params::filterTypeNames();
    for (int i = 0; i < typeNames.size(); ++i)
        types.addItem (typeNames[i], true, curType == i, [set, i] { set ("type", (float) i, "Tipo"); });
    const auto slopeNames = params::slopeNames();
    for (int i = 0; i < slopeNames.size(); ++i)
        slopes.addItem (slopeNames[i], true, curSlope == i, [set, i] { set ("slope", (float) i, "Pendiente"); });
    const auto placeNames = params::placementNames();
    for (int i = 0; i < placeNames.size(); ++i)
        places.addItem (placeNames[i], true, curPlace == i, [set, i] { set ("place", (float) i, theme::ui ("Ubicación")); });
    m.addSectionHeader ("Banda " + juce::String (band + 1));
    m.addSubMenu ("Tipo", types);
    m.addSubMenu ("Pendiente (cortes)", slopes);
    m.addSubMenu ("Canal", places);
    m.addSeparator();
    m.addItem ("Eliminar", [this, set] { set ("on", 0.0f, "Eliminar banda"); setSelectedBand (-1); });
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition());
}
} // namespace prism
