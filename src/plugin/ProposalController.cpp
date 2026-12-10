#include "ProposalController.h"

#include "Parameters.h"

namespace prism
{
using namespace analysis;

namespace
{
    SuggestInput makeInput (const AnalysisSummary& s)
    {
        SuggestInput in;
        in.sampleRate = s.sampleRate > 0 ? s.sampleRate : 48000.0;
        in.instrument = s.effective();
        in.stereo = s.stereo;
        for (size_t i = 0; i < s.curveFreqs.size() && i < s.curveDb.size(); ++i)
        {
            in.freqs.push_back (s.curveFreqs[i]);
            in.levelDb.push_back (s.curveDb[i]);
        }
        in.findings = s.findings;
        in.percussiveRatio = s.percussiveRatio;
        in.medianF0 = s.medianF0;
        return in;
    }
} // namespace

ProposalController::ProposalController (CompareSlots& s, juce::AudioProcessorValueTreeState& st, std::function<void()> changed)
    : slots (s), state (st), bandSourceChanged (std::move (changed))
{
    intensityPct = state.getRawParameterValue (params::kIntensity);
    startTimerHz (10);
}

ProposalController::~ProposalController()
{
    stopTimer();
    *alive = false;
    pool.removeAllJobs (true, 10000);
}

std::shared_ptr<const CandidateSet> ProposalController::getSet() const
{
    std::lock_guard<std::mutex> lock (mutex);
    return set;
}

void ProposalController::regenerate (std::shared_ptr<const AnalysisSummary> summary)
{
    const int job = ++jobCounter;
    if (! summary || summary->curveFreqs.size() < 8)
    {
        {
            std::lock_guard<std::mutex> lock (mutex);
            set.reset();
        }
        std::weak_ptr<bool> weak = alive;
        juce::MessageManager::callAsync ([this, weak]
        {
            if (auto a = weak.lock(); a && *a) { listen (CompareSlots::kOff); notify(); }
        });
        return;
    }
    generating = true;
    auto in = makeInput (*summary);
    pool.addJob ([this, in = std::move (in), job]
    {
        auto result = std::make_shared<CandidateSet> (generateCandidates (in));
        if (job != jobCounter.load())
            return; // llegó un análisis más nuevo: este resultado ya no sirve
        std::array<BandArray, 3> curves;
        for (size_t k = 0; k < 3; ++k) curves[k] = result->candidates[k].bands;
        slots.load (curves);
        {
            std::lock_guard<std::mutex> lock (mutex);
            set = result;
            input = in;
        }
        updateMatchGains();
        generating = false;
        if (bandSourceChanged) bandSourceChanged();
        std::weak_ptr<bool> weak = alive;
        juce::MessageManager::callAsync ([this, weak] { if (auto a = weak.lock(); a && *a) notify(); });
    });
}

bool ProposalController::waitForGeneration (int timeoutMs)
{
    const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) timeoutMs;
    while (generating.load() && juce::Time::getMillisecondCounter() < end)
        juce::Thread::sleep (5);
    return ! generating.load();
}

int ProposalController::candidateForDisplay (int displaySlot) const noexcept
{
    if (displaySlot < 1 || displaySlot > 3) return -1;
    return order[(size_t) (displaySlot - 1)];
}

float ProposalController::matchGainDbFor (int displaySlot) const
{
    const int c = candidateForDisplay (displaySlot);
    if (c < 0) return 0.0f;
    std::lock_guard<std::mutex> lock (mutex);
    if (! set) return 0.0f;
    const double intensity = intensityPct ? intensityPct->load() / 100.0 : 1.0;
    const double change = estimateLoudnessChangeDb (input, set->candidates[(size_t) c].bands, intensity);
    return (float) juce::jlimit (-18.0, 18.0, -change);
}

void ProposalController::updateMatchGains()
{
    // Las ranuras de audio se indexan por propuesta real (1..3 = A..C), no por posición mostrada.
    std::lock_guard<std::mutex> lock (mutex);
    lastIntensity = intensityPct ? intensityPct->load() : 100.0f;
    slots.setMatchGainDb (CompareSlots::kOriginal, 0.0f);
    if (! set) return;
    for (int c = 0; c < 3; ++c)
    {
        const double change = estimateLoudnessChangeDb (input, set->candidates[(size_t) c].bands, lastIntensity / 100.0);
        slots.setMatchGainDb (c + 1, (float) juce::jlimit (-18.0, 18.0, -change));
    }
}

void ProposalController::timerCallback()
{
    if (intensityPct && std::abs (intensityPct->load() - lastIntensity) > 0.01f)
        updateMatchGains();
}

void ProposalController::listen (int displaySlot)
{
    int audioSlot = CompareSlots::kOff;
    if (displaySlot == CompareSlots::kOriginal)
        audioSlot = CompareSlots::kOriginal;
    else if (displaySlot >= 1 && displaySlot <= 3 && getSet() != nullptr)
        audioSlot = candidateForDisplay (displaySlot) + 1;
    listening = audioSlot == CompareSlots::kOff ? CompareSlots::kOff : displaySlot;
    slots.select (audioSlot);
    if (bandSourceChanged) bandSourceChanged();
    notify();
}

void ProposalController::setBlind (bool shouldBeBlind)
{
    blind = shouldBeBlind;
    revealed = false;
    order = { 0, 1, 2 };
    if (blind)
    {
        auto& rng = juce::Random::getSystemRandom();
        for (int i = 2; i > 0; --i)
            std::swap (order[(size_t) i], order[(size_t) rng.nextInt (i + 1)]);
    }
    if (listening >= 1) listen (listening); // la posición sigue sonando, ahora con su propuesta asignada
    else notify();
}

void ProposalController::setParam (const juce::String& id, float value)
{
    // A través del árbol de estado: el cambio queda registrado al instante en el UndoManager (una sola
    // transacción) y el APVTS lo propaga al parámetro y al host.
    if (auto* p = state.getParameter (id))
    {
        const float legal = p->convertFrom0to1 (p->convertTo0to1 (value));
        p->beginChangeGesture();
        state.getParameterAsValue (id).setValue (legal);
        p->endChangeGesture();
    }
}

void ProposalController::apply (int displaySlot)
{
    const auto current = getSet();
    const int c = candidateForDisplay (displaySlot);
    if (! current || c < 0) return;
    const auto& cand = current->candidates[(size_t) c];

    if (auto* um = state.undoManager)
        um->beginNewTransaction (juce::String::fromUTF8 ("Aplicar propuesta ") + cand.key + " · " + juce::String::fromUTF8 (cand.name.c_str()));
    for (int b = 0; b < kMaxBands; ++b)
    {
        const auto& p = cand.bands[(size_t) b];
        if (p.enabled)
        {
            setParam (params::bandId (b, "type"), (float) p.type);
            setParam (params::bandId (b, "freq"), (float) p.freqHz);
            setParam (params::bandId (b, "gain"), (float) p.gainDb);
            setParam (params::bandId (b, "q"), (float) p.q);
            setParam (params::bandId (b, "slope"), (float) p.slope);
            setParam (params::bandId (b, "place"), (float) p.placement);
        }
        setParam (params::bandId (b, "on"), p.enabled ? 1.0f : 0.0f);
    }
    if (blind && ! revealed)
    {
        ++votes[(size_t) c];
        revealed = true;
    }
    appliedKey = cand.key;
    // Las bandas ya son idénticas a la propuesta: dejar de comparar no produce ningún salto.
    listening = CompareSlots::kOff;
    slots.select (CompareSlots::kOff);
    if (bandSourceChanged) bandSourceChanged();
    notify();
}

juce::ValueTree ProposalController::toValueTree() const
{
    juce::ValueTree v ("PROPOSALS");
    v.setProperty ("votes", juce::String (votes[0]) + "," + juce::String (votes[1]) + "," + juce::String (votes[2]), nullptr);
    v.setProperty ("applied", appliedKey, nullptr);
    return v;
}

void ProposalController::fromValueTree (const juce::ValueTree& v)
{
    if (! v.isValid()) return;
    const auto parts = juce::StringArray::fromTokens (v["votes"].toString(), ",", "");
    for (int i = 0; i < 3 && i < parts.size(); ++i) votes[(size_t) i] = parts[i].getIntValue();
    appliedKey = v["applied"].toString();
}

} // namespace prism
