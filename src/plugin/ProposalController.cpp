#include "ProposalController.h"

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
        in.confidence = s.userOverride ? 1.0 : s.confidence;
        in.levelProfile = s.levelProfile;
        in.resonances = s.resonances;
        return in;
    }

    bool sameBand (const BandParams& a, const BandParams& b)
    {
        if (a.enabled != b.enabled) return false;
        if (! a.enabled) return true;
        return a.type == b.type && a.placement == b.placement
               && (a.type != FilterType::LowCut && a.type != FilterType::HighCut ? true : a.slope == b.slope)
               && std::abs (std::log (a.freqHz / b.freqHz)) < 0.005
               && (! typeHasGain (a.type) || std::abs (a.gainDb - b.gainDb) < 0.05)
               && std::abs (std::log (a.q / b.q)) < 0.01
               && a.dynamic == b.dynamic
               && (! a.dynamic || (std::abs (a.dynThresholdDb - b.dynThresholdDb) < 0.05 && std::abs (a.dynRangeDb - b.dynRangeDb) < 0.05
                                   && std::abs (std::log (a.dynRatio / b.dynRatio)) < 0.01
                                   && std::abs (std::log (a.dynAttackMs / b.dynAttackMs)) < 0.01
                                   && std::abs (std::log (a.dynReleaseMs / b.dynReleaseMs)) < 0.01));
    }
} // namespace

juce::String bandsToString (const BandArray& bands)
{
    juce::StringArray parts;
    for (int b = 0; b < kMaxBands; ++b)
    {
        const auto& p = bands[(size_t) b];
        if (! p.enabled) continue;
        parts.add (juce::String (b) + ":" + juce::String ((int) p.type) + ":" + juce::String (p.freqHz, 3) + ":"
                   + juce::String (p.gainDb, 3) + ":" + juce::String (p.q, 4) + ":" + juce::String (p.slope) + ":"
                   + juce::String ((int) p.placement)
                   // Fase 6: los campos dinámicos solo se escriben si la banda es dinámica (formato antiguo intacto).
                   + (p.dynamic ? ":1:" + juce::String (p.dynThresholdDb, 2) + ":" + juce::String (p.dynRangeDb, 3) + ":"
                                      + juce::String (p.dynRatio, 3) + ":" + juce::String (p.dynAttackMs, 3) + ":"
                                      + juce::String (p.dynReleaseMs, 2)
                                : juce::String()));
    }
    return parts.joinIntoString (";");
}

BandArray bandsFromString (const juce::String& s)
{
    BandArray out {};
    for (const auto& part : juce::StringArray::fromTokens (s, ";", ""))
    {
        const auto f = juce::StringArray::fromTokens (part, ":", "");
        if (f.size() != 7 && f.size() != 13) continue;
        const int b = f[0].getIntValue();
        if (b < 0 || b >= kMaxBands) continue;
        auto& p = out[(size_t) b];
        p.enabled = true;
        p.type = (FilterType) juce::jlimit (0, (int) FilterType::Count - 1, f[1].getIntValue());
        p.freqHz = f[2].getDoubleValue();
        p.gainDb = f[3].getDoubleValue();
        p.q = f[4].getDoubleValue();
        p.slope = juce::jlimit (0, kSlopeCount - 1, f[5].getIntValue());
        p.placement = (Placement) juce::jlimit (0, (int) Placement::Count - 1, f[6].getIntValue());
        if (f.size() == 13 && f[7].getIntValue() == 1)
        {
            p.dynamic = true;
            p.dynThresholdDb = juce::jlimit (kMinDynThresholdDb, kMaxDynThresholdDb, f[8].getDoubleValue());
            p.dynRangeDb = juce::jlimit (-kMaxDynRangeDb, kMaxDynRangeDb, f[9].getDoubleValue());
            p.dynRatio = juce::jlimit (kMinDynRatio, kMaxDynRatio, f[10].getDoubleValue());
            p.dynAttackMs = juce::jlimit (kMinDynAttackMs, kMaxDynAttackMs, f[11].getDoubleValue());
            p.dynReleaseMs = juce::jlimit (kMinDynReleaseMs, kMaxDynReleaseMs, f[12].getDoubleValue());
        }
    }
    return out;
}

ProposalController::ProposalController (CompareSlots& s, juce::AudioProcessorValueTreeState& st, std::function<void()> changed)
    : slots (s), state (st), bandSourceChanged (std::move (changed)), snapshot (st)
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

BandArray ProposalController::currentBands() const
{
    BandArray b {};
    snapshot.readBands (b);
    return b;
}

void ProposalController::regenerate (std::shared_ptr<const AnalysisSummary> summary, bool newAnalysis)
{
    startGeneration (std::move (summary), newAnalysis);
}

void ProposalController::startGeneration (std::shared_ptr<const AnalysisSummary> summary, bool newAnalysis)
{
    const int job = ++jobCounter;
    {
        std::lock_guard<std::mutex> lock (mutex);
        lastSummary = summary;
    }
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
    // Bandas bloqueadas: se pasan al generador y se mantienen en su posición
    const auto now = currentBands();
    std::array<bool, kMaxBands> lockMask {};
    int lockedCount = 0;
    for (int b = 0; b < kMaxBands; ++b)
        if (locks[(size_t) b])
        {
            lockMask[(size_t) b] = true;
            ++lockedCount;
            if (now[(size_t) b].enabled) in.lockedBands.push_back (now[(size_t) b]);
        }
    in.maxBands = kMaxBands - lockedCount;

    pool.addJob ([this, in = std::move (in), job, now, lockMask, newAnalysis]
    {
        auto result = std::make_shared<CandidateSet> (generateCandidates (in));
        if (job != jobCounter.load())
            return; // llegó un análisis más nuevo: este resultado ya no sirve
        std::array<BandArray, 3> full {};
        for (size_t k = 0; k < 3; ++k)
        {
            // Las bandas de la propuesta van a las posiciones libres, en orden; las bloqueadas, en la suya
            int src = 0;
            for (int b = 0; b < kMaxBands; ++b)
            {
                if (lockMask[(size_t) b]) { full[k][(size_t) b] = now[(size_t) b]; continue; }
                if (src < result->candidates[k].numBands) full[k][(size_t) b] = result->candidates[k].bands[(size_t) src++];
            }
        }
        slots.load (full);
        {
            std::lock_guard<std::mutex> lock (mutex);
            set = result;
            input = in;
            composed = full;
        }
        updateMatchGains();
        generating = false;
        if (bandSourceChanged) bandSourceChanged();
        std::weak_ptr<bool> weak = alive;
        juce::MessageManager::callAsync ([this, weak, newAnalysis]
        {
            if (auto a = weak.lock(); a && *a)
            {
                // Un análisis nuevo invalida las versiones personalizadas guardadas de las propuestas anteriores
                // (la propuesta aplicada sigue sirviendo de referencia hasta que se aplique otra).
                if (newAnalysis) for (auto& c : custom) c.reset();
                notify();
            }
        });
    });
}

bool ProposalController::waitForGeneration (int timeoutMs)
{
    const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) timeoutMs;
    juce::Thread::sleep (2);
    while (generating.load() && juce::Time::getMillisecondCounter() < end)
        juce::Thread::sleep (5);
    return ! generating.load();
}

int ProposalController::candidateForDisplay (int displaySlot) const noexcept
{
    if (displaySlot < 1 || displaySlot > 3) return -1;
    return order[(size_t) (displaySlot - 1)];
}

int ProposalController::displayForCandidate (int candidate) const noexcept
{
    for (int i = 0; i < 3; ++i)
        if (order[(size_t) i] == candidate) return i + 1;
    return -1;
}

std::optional<double> ProposalController::loudnessChangeOnSignal (const BandArray& bands, double intensity) const
{
    std::lock_guard<std::mutex> lock (mutex);
    if (input.freqs.size() < 8) return std::nullopt;
    return estimateLoudnessChangeDb (input, bands, intensity);
}

float ProposalController::matchGainDbFor (int displaySlot) const
{
    const double intensity = intensityPct ? intensityPct->load() / 100.0 : 1.0;
    if (displaySlot == CompareSlots::kCurrent)
    {
        const auto change = loudnessChangeOnSignal (currentBands(), intensity);
        return (float) juce::jlimit (-18.0, 18.0, -change.value_or (0.0));
    }
    const int c = candidateForDisplay (displaySlot);
    if (c < 0) return 0.0f;
    std::lock_guard<std::mutex> lock (mutex);
    if (! set) return 0.0f;
    return (float) juce::jlimit (-18.0, 18.0, -estimateLoudnessChangeDb (input, composed[(size_t) c], intensity));
}

void ProposalController::updateMatchGains()
{
    // Las ranuras de audio se indexan por propuesta real (1..3 = A..C), no por posición mostrada.
    const auto now = currentBands();
    std::lock_guard<std::mutex> lock (mutex);
    lastIntensity = intensityPct ? intensityPct->load() : 100.0f;
    lastCurrent = now;
    slots.setMatchGainDb (CompareSlots::kOriginal, 0.0f);
    if (input.freqs.size() >= 8)
        slots.setMatchGainDb (CompareSlots::kCurrent,
                              (float) juce::jlimit (-18.0, 18.0, -estimateLoudnessChangeDb (input, now, lastIntensity / 100.0)));
    if (! set) return;
    for (int c = 0; c < 3; ++c)
        slots.setMatchGainDb (c + 1, (float) juce::jlimit (-18.0, 18.0,
                                                           -estimateLoudnessChangeDb (input, composed[(size_t) c], lastIntensity / 100.0)));
}

void ProposalController::timerCallback()
{
    const auto now = currentBands();
    bool changed = intensityPct && std::abs (intensityPct->load() - lastIntensity) > 0.01f;
    for (int b = 0; b < kMaxBands && ! changed; ++b)
        changed = ! sameBand (now[(size_t) b], lastCurrent[(size_t) b]);
    if (changed)
    {
        updateMatchGains();
        notify(); // el indicador "modificada" depende de las bandas actuales
    }
}

void ProposalController::listen (int displaySlot)
{
    int audioSlot = CompareSlots::kOff;
    if (displaySlot == CompareSlots::kOriginal)
        audioSlot = CompareSlots::kOriginal;
    else if (displaySlot == CompareSlots::kCurrent)
        audioSlot = CompareSlots::kCurrent;
    else if (displaySlot >= 1 && displaySlot <= 3 && getSet() != nullptr)
        audioSlot = candidateForDisplay (displaySlot) + 1;
    listening = audioSlot == CompareSlots::kOff ? CompareSlots::kOff : displaySlot;
    if (audioSlot == CompareSlots::kCurrent) updateMatchGains();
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
    if (listening >= 1 && listening <= 3) listen (listening); // la posición sigue sonando con su propuesta asignada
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

void ProposalController::syncTree()
{
    // Vuelca al árbol de estado los cambios de parámetros aún pendientes (el APVTS lo hace con un temporizador).
    // Así el árbol no está desfasado (escribir un valor "igual" al antiguo no tendría efecto) y esos cambios
    // quedan en la acción de deshacer anterior, no en la nueva.
    state.copyState();
}

void ProposalController::writeBand (int b, const BandParams& p)
{
    if (p.enabled)
    {
        setParam (params::bandId (b, "type"), (float) p.type);
        setParam (params::bandId (b, "freq"), (float) p.freqHz);
        setParam (params::bandId (b, "gain"), (float) p.gainDb);
        setParam (params::bandId (b, "q"), (float) p.q);
        setParam (params::bandId (b, "slope"), (float) p.slope);
        setParam (params::bandId (b, "place"), (float) p.placement);
        setParam (params::bandId (b, "active"), 1.0f);
        setParam (params::bandId (b, "dyn"), p.dynamic ? 1.0f : 0.0f);
        if (p.dynamic)
        {
            setParam (params::bandId (b, "thr"), (float) p.dynThresholdDb);
            setParam (params::bandId (b, "range"), (float) p.dynRangeDb);
            setParam (params::bandId (b, "ratio"), (float) p.dynRatio);
            setParam (params::bandId (b, "att"), (float) p.dynAttackMs);
            setParam (params::bandId (b, "rel"), (float) p.dynReleaseMs);
        }
    }
    setParam (params::bandId (b, "on"), p.enabled ? 1.0f : 0.0f);
}

void ProposalController::apply (int displaySlot)
{
    const auto current = getSet();
    const int c = candidateForDisplay (displaySlot);
    if (! current || c < 0) return;
    const auto& cand = current->candidates[(size_t) c];
    BandArray original;
    {
        std::lock_guard<std::mutex> lock (mutex);
        original = composed[(size_t) c];
    }
    const auto now = currentBands();

    // La versión personalizada de la propuesta que se abandona se conserva para volver a ella
    if (activeCandidate >= 0 && activeCandidate != c && isModified())
        custom[(size_t) activeCandidate] = now;

    BandArray target = custom[(size_t) c].value_or (original);
    for (int b = 0; b < kMaxBands; ++b)
        if (locks[(size_t) b]) target[(size_t) b] = now[(size_t) b]; // lo bloqueado no se toca

    syncTree();
    if (auto* um = state.undoManager)
        um->beginNewTransaction (juce::String::fromUTF8 ("Aplicar propuesta ") + cand.key + " · " + juce::String::fromUTF8 (cand.name.c_str()));
    for (int b = 0; b < kMaxBands; ++b)
        if (! locks[(size_t) b]) writeBand (b, target[(size_t) b]);

    if (blind && ! revealed)
    {
        ++votes[(size_t) c];
        revealed = true;
    }
    applied[(size_t) c] = original;
    activeCandidate = c;
    // Las bandas ya son idénticas a lo que sonaba: dejar de comparar no produce ningún salto.
    listening = CompareSlots::kOff;
    slots.select (CompareSlots::kOff);
    updateMatchGains();
    if (bandSourceChanged) bandSourceChanged();
    notify();
}

std::optional<BandArray> ProposalController::getAppliedOriginal() const
{
    if (activeCandidate < 0) return std::nullopt;
    return applied[(size_t) activeCandidate];
}

bool ProposalController::isBandModified (int band) const
{
    const auto ref = getAppliedOriginal();
    if (! ref || band < 0 || band >= kMaxBands) return false;
    return ! sameBand (currentBands()[(size_t) band], (*ref)[(size_t) band]);
}

bool ProposalController::isModified() const
{
    const auto ref = getAppliedOriginal();
    if (! ref) return false;
    const auto now = currentBands();
    for (int b = 0; b < kMaxBands; ++b)
        if (! locks[(size_t) b] && ! sameBand (now[(size_t) b], (*ref)[(size_t) b])) return true;
    return false;
}

void ProposalController::restoreBand (int band)
{
    const auto ref = getAppliedOriginal();
    if (! ref || band < 0 || band >= kMaxBands) return;
    syncTree();
    if (auto* um = state.undoManager) um->beginNewTransaction ("Restaurar banda " + juce::String (band + 1));
    writeBand (band, (*ref)[(size_t) band]);
    notify();
}

void ProposalController::restoreAll()
{
    const auto ref = getAppliedOriginal();
    if (! ref) return;
    syncTree();
    if (auto* um = state.undoManager)
        um->beginNewTransaction (juce::String::fromUTF8 ("Restaurar propuesta ") + getAppliedKey());
    for (int b = 0; b < kMaxBands; ++b)
        if (! locks[(size_t) b]) writeBand (b, (*ref)[(size_t) b]);
    custom[(size_t) activeCandidate].reset();
    notify();
}

void ProposalController::setLocked (int band, bool locked)
{
    if (band < 0 || band >= kMaxBands || locks[(size_t) band] == locked) return;
    locks[(size_t) band] = locked;
    // Las propuestas se recalculan para respetar el nuevo bloqueo (no requiere volver a analizar)
    std::shared_ptr<const AnalysisSummary> s;
    {
        std::lock_guard<std::mutex> lock (mutex);
        s = lastSummary;
    }
    if (s) startGeneration (s, false);
    notify();
}

juce::ValueTree ProposalController::toValueTree() const
{
    juce::ValueTree v ("PROPOSALS");
    v.setProperty ("votes", juce::String (votes[0]) + "," + juce::String (votes[1]) + "," + juce::String (votes[2]), nullptr);
    v.setProperty ("applied", getAppliedKey(), nullptr);
    juce::String lockStr;
    for (bool l : locks) lockStr << (l ? "1" : "0");
    v.setProperty ("locks", lockStr, nullptr);
    for (int k = 0; k < 3; ++k)
    {
        if (applied[(size_t) k]) v.setProperty ("original" + juce::String (k), bandsToString (*applied[(size_t) k]), nullptr);
        if (custom[(size_t) k]) v.setProperty ("custom" + juce::String (k), bandsToString (*custom[(size_t) k]), nullptr);
    }
    return v;
}

void ProposalController::fromValueTree (const juce::ValueTree& v)
{
    // Estado por defecto (proyectos anteriores a la Fase 4 no tienen estas propiedades)
    locks = {};
    applied = {};
    custom = {};
    activeCandidate = -1;
    if (! v.isValid()) return;
    const auto parts = juce::StringArray::fromTokens (v["votes"].toString(), ",", "");
    for (int i = 0; i < 3 && i < parts.size(); ++i) votes[(size_t) i] = parts[i].getIntValue();
    const auto key = v["applied"].toString();
    const auto lockStr = v["locks"].toString();
    for (int b = 0; b < kMaxBands && b < lockStr.length(); ++b) locks[(size_t) b] = lockStr[b] == '1';
    for (int k = 0; k < 3; ++k)
    {
        if (v.hasProperty ("original" + juce::String (k))) applied[(size_t) k] = bandsFromString (v["original" + juce::String (k)].toString());
        if (v.hasProperty ("custom" + juce::String (k))) custom[(size_t) k] = bandsFromString (v["custom" + juce::String (k)].toString());
    }
    if (key.length() == 1)
    {
        const int k = key[0] - 'A';
        // Fase 3 guardaba solo la letra: sin la propuesta original no hay referencia que comparar
        if (k >= 0 && k < 3 && applied[(size_t) k]) activeCandidate = k;
    }
}

} // namespace prism
