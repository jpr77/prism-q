#include "AnalysisController.h"

#include <cmath>

#include "PrismQData.h"

namespace prism
{
using namespace analysis;

const VggTagger& sharedTagger()
{
    static const VggTagger tagger = []
    {
        VggTagger t;
        PqnnFile f;
        if (f.parse (PrismQData::mtt_vgg_pqnn, (size_t) PrismQData::mtt_vgg_pqnnSize))
            t.load (f);
        return t;
    }();
    return tagger;
}

AnalysisController::AnalysisController (AnalysisRecorder& r) : juce::Thread ("PRISM Q analysis"), recorder (r) {}

AnalysisController::~AnalysisController()
{
    *alive = false;
    stopTimer();
    stopThread (10000);
}

void AnalysisController::startListening()
{
    if (phase == Phase::Analyzing)
        return;
    recorder.acknowledge();
    recorder.requestStart();
    stopRequested = false;
    lastRecorded = -1.0;
    stalledTicks = 0;
    phase = Phase::Listening;
    message = juce::String::fromUTF8 ("Reproduce el audio en tu DAW: escuchando…");
    startTimerHz (10);
    notify();
}

void AnalysisController::stopListening()
{
    if (phase == Phase::Listening)
    {
        stopRequested = true;
        recorder.requestStop();
    }
}

void AnalysisController::timerCallback()
{
    if (phase != Phase::Listening)
    {
        stopTimer();
        return;
    }
    if (recorder.getState() == AnalysisRecorder::Finished)
    {
        if (recorder.activeSeconds() < 2.0)
        {
            recorder.acknowledge();
            phase = Phase::Error;
            message = juce::String::fromUTF8 ("No llegó señal suficiente (mínimo 2 s). Reproduce la pista y vuelve a pulsar Analyze.");
            stopTimer();
            notify();
            return;
        }
        recorder.copyOut (jobLeft, jobRight);
        jobRate = recorder.getSampleRate();
        recorder.acknowledge();
        phase = Phase::Analyzing;
        message = juce::String::fromUTF8 ("Analizando: espectro, dinámica, resonancias e instrumento…");
        stopTimer();
        stopThread (10000);
        startThread (juce::Thread::Priority::low);
        notify();
        return;
    }
    // ¿Llega audio? Si el host no procesa (transporte parado en algunos DAW), la grabación no avanza.
    const double rec = recorder.recordedSeconds();
    stalledTicks = (rec == lastRecorded) ? stalledTicks + 1 : 0;
    lastRecorded = rec;
    if (stopRequested && stalledTicks >= 5)
    {
        recorder.cancel();
        phase = Phase::Error;
        message = juce::String::fromUTF8 ("No llega audio al plugin: inicia la reproducción en tu DAW y vuelve a pulsar Analyze.");
        stopTimer();
        notify();
        return;
    }
    if (recorder.getState() == AnalysisRecorder::Recording)
    {
        const double a = recorder.activeSeconds();
        message = a < 0.5 ? juce::String::fromUTF8 ("Esperando señal: reproduce el audio en tu DAW…")
                          : juce::String::fromUTF8 ("Escuchando… ") + juce::String (a, 1) + " s de " + juce::String ((int) AnalysisRecorder::kTargetActiveSeconds)
                                + juce::String::fromUTF8 (" (pulsa de nuevo para analizar ya)");
    }
    notify();
}

void AnalysisController::run()
{
    auto result = std::make_shared<AnalysisResult> (analyze (jobLeft, jobRight, jobRate, sharedTagger()));
    jobLeft.clear();
    jobRight.clear();
    std::weak_ptr<bool> weak = alive;
    juce::MessageManager::callAsync ([this, weak, result]
    {
        if (auto a = weak.lock(); a && *a)
            finishAnalysis (result);
    });
}

namespace
{
    std::shared_ptr<AnalysisSummary> summarize (const AnalysisResult& r)
    {
        auto s = std::make_shared<AnalysisSummary>();
        const auto& c = r.classification;
        s->detected = c.best;
        s->confidence = c.confidence;
        std::vector<std::pair<double, int>> ranked;
        for (int i = 0; i < kNumInstruments - 1; ++i) ranked.push_back ({ c.probs[(size_t) i], i });
        std::sort (ranked.rbegin(), ranked.rend());
        for (size_t i = 0; i < 4 && i < ranked.size(); ++i)
            s->alternatives.push_back ({ (Instrument) ranked[i].second, ranked[i].first });
        for (size_t i = 0; i < 6 && i < c.topTags.size(); ++i)
            s->tags.push_back (c.topTags[i]);
        const auto& sp = r.spectrum;
        s->lufs = r.loudness.integratedLufs;
        s->lra = r.loudness.loudnessRange;
        s->peakDbfs = sp.peakDbfs;
        s->crestDb = sp.crestDb;
        s->correlation = sp.correlation;
        s->width = sp.widthRatio;
        s->noiseFloor = sp.noiseFloorDbfs;
        s->stereo = sp.stereo;
        s->medianF0 = r.pitch.medianF0;
        s->sampleRate = r.sampleRate;
        s->percussiveRatio = sp.percussiveRatio;
        s->durationSec = r.durationSec;
        s->processingSec = r.processingSec;
        s->findings = r.findings;
        s->resonances = r.resonances.resonances;
        s->levelProfile = r.levelProfile;
        // Curva del espectro analizado a 1/6 oct (cada 4 puntos de la malla de 1/24)
        for (size_t g = 0; g < sp.grid.freqs.size(); g += 4)
        {
            s->curveFreqs.push_back ((float) sp.grid.freqs[g]);
            s->curveDb.push_back (sp.smoothDb[g]);
        }
        return s;
    }
} // namespace

void AnalysisController::finishAnalysis (std::shared_ptr<AnalysisResult> result)
{
    if (! result->valid)
    {
        phase = Phase::Error;
        message = juce::String::fromUTF8 (result->error.c_str());
        notify();
        return;
    }
    {
        std::lock_guard<std::mutex> lock (mutex);
        lastResult = result;
        summary = summarize (*result);
    }
    if (onSummaryChanged) onSummaryChanged (getSummary(), false);
    phase = Phase::Done;
    message = juce::String::fromUTF8 ("Análisis completado en ") + juce::String (result->processingSec, 1) + " s.";
    notify();
}

std::shared_ptr<const AnalysisSummary> AnalysisController::getSummary() const
{
    std::lock_guard<std::mutex> lock (mutex);
    return summary;
}

std::shared_ptr<const AnalysisResult> AnalysisController::getLastResult() const
{
    std::lock_guard<std::mutex> lock (mutex);
    return lastResult;
}

void AnalysisController::setOverride (std::optional<Instrument> instrument)
{
    {
        std::lock_guard<std::mutex> lock (mutex);
        if (! summary) return;
        auto s = std::make_shared<AnalysisSummary> (*summary);
        s->userOverride = instrument;
        if (lastResult)
            s->findings = detectFindings (*lastResult, s->effective());
        summary = s;
    }
    if (onSummaryChanged) onSummaryChanged (getSummary(), false);
    notify();
}

juce::ValueTree AnalysisController::toValueTree() const
{
    auto s = getSummary();
    juce::ValueTree v ("ANALYSIS");
    if (! s) return v;
    v.setProperty ("detected", instrumentKey (s->detected), nullptr);
    v.setProperty ("override", s->userOverride ? instrumentKey (*s->userOverride) : "", nullptr);
    v.setProperty ("confidence", s->confidence, nullptr);
    v.setProperty ("lufs", s->lufs, nullptr);
    v.setProperty ("lra", s->lra, nullptr);
    v.setProperty ("peak", s->peakDbfs, nullptr);
    v.setProperty ("crest", s->crestDb, nullptr);
    v.setProperty ("corr", s->correlation, nullptr);
    v.setProperty ("width", s->width, nullptr);
    v.setProperty ("noise", s->noiseFloor, nullptr);
    v.setProperty ("f0", s->medianF0, nullptr);
    v.setProperty ("duration", s->durationSec, nullptr);
    v.setProperty ("stereo", s->stereo, nullptr);
    v.setProperty ("rate", s->sampleRate, nullptr);
    v.setProperty ("percussive", s->percussiveRatio, nullptr);
    juce::StringArray alt, tags, freqs, dbs;
    for (auto& a : s->alternatives) alt.add (juce::String (instrumentKey (a.first)) + ":" + juce::String (a.second, 4));
    for (auto& t : s->tags) tags.add (juce::String (t.first) + ":" + juce::String (t.second, 4));
    for (size_t i = 0; i < s->curveFreqs.size(); ++i) { freqs.add (juce::String (s->curveFreqs[i], 1)); dbs.add (juce::String (s->curveDb[i], 2)); }
    v.setProperty ("alternatives", alt.joinIntoString (","), nullptr);
    v.setProperty ("tags", tags.joinIntoString (","), nullptr);
    v.setProperty ("curveFreqs", freqs.joinIntoString (","), nullptr);
    v.setProperty ("curveDb", dbs.joinIntoString (","), nullptr);
    if (s->levelProfile.valid())
    {
        juce::StringArray lp;
        for (size_t i = 0; i < s->levelProfile.freqs.size(); ++i)
            lp.add (juce::String (s->levelProfile.freqs[i], 1) + ":" + juce::String (s->levelProfile.p50[i], 2) + ":"
                    + juce::String (s->levelProfile.p90[i], 2) + ":" + juce::String (s->levelProfile.p99[i], 2));
        v.setProperty ("levelProfile", lp.joinIntoString (","), nullptr);
        v.setProperty ("levelBroad", juce::String (s->levelProfile.broadP50, 2) + ":" + juce::String (s->levelProfile.broadP90, 2), nullptr);
    }
    for (auto& f : s->findings)
    {
        juce::ValueTree c ("FINDING");
        c.setProperty ("type", (int) f.type, nullptr);
        c.setProperty ("severity", f.severity, nullptr);
        c.setProperty ("lo", f.freqLo, nullptr);
        c.setProperty ("hi", f.freqHi, nullptr);
        c.setProperty ("value", f.valueDb, nullptr);
        c.setProperty ("text", juce::String::fromUTF8 (f.text.c_str()), nullptr);
        v.appendChild (c, nullptr);
    }
    for (auto& r : s->resonances)
    {
        juce::ValueTree c ("RESONANCE");
        c.setProperty ("freq", r.freqHz, nullptr);
        c.setProperty ("prom", r.prominenceDb, nullptr);
        c.setProperty ("q", r.q, nullptr);
        c.setProperty ("persistence", r.persistence, nullptr);
        v.appendChild (c, nullptr);
    }
    return v;
}

void AnalysisController::fromValueTree (const juce::ValueTree& v)
{
    if (! v.isValid() || ! v.hasProperty ("detected"))
        return;
    auto s = std::make_shared<AnalysisSummary>();
    s->detected = instrumentFromKey (v["detected"].toString().toStdString());
    const auto ov = v["override"].toString();
    if (ov.isNotEmpty()) s->userOverride = instrumentFromKey (ov.toStdString());
    s->confidence = v["confidence"];
    s->lufs = v["lufs"]; s->lra = v["lra"]; s->peakDbfs = v["peak"]; s->crestDb = v["crest"];
    s->correlation = v["corr"]; s->width = v["width"]; s->noiseFloor = v["noise"]; s->medianF0 = v["f0"];
    s->durationSec = v["duration"]; s->stereo = v["stereo"];
    s->sampleRate = v.getProperty ("rate", 48000.0); s->percussiveRatio = v.getProperty ("percussive", 0.0);
    for (auto& item : juce::StringArray::fromTokens (v["alternatives"].toString(), ",", ""))
        s->alternatives.push_back ({ instrumentFromKey (item.upToFirstOccurrenceOf (":", false, false).toStdString()),
                                     item.fromFirstOccurrenceOf (":", false, false).getDoubleValue() });
    for (auto& item : juce::StringArray::fromTokens (v["tags"].toString(), ",", ""))
        s->tags.push_back ({ item.upToFirstOccurrenceOf (":", false, false).toStdString(),
                             (float) item.fromFirstOccurrenceOf (":", false, false).getDoubleValue() });
    const auto fr = juce::StringArray::fromTokens (v["curveFreqs"].toString(), ",", "");
    const auto db = juce::StringArray::fromTokens (v["curveDb"].toString(), ",", "");
    for (int i = 0; i < juce::jmin (fr.size(), db.size()); ++i)
    {
        s->curveFreqs.push_back (fr[i].getFloatValue());
        s->curveDb.push_back (db[i].getFloatValue());
    }
    if (const auto lb = juce::StringArray::fromTokens (v["levelBroad"].toString(), ":", ""); lb.size() == 2)
    {
        s->levelProfile.broadP50 = lb[0].getFloatValue();
        s->levelProfile.broadP90 = lb[1].getFloatValue();
        s->levelProfile.hasBroad = true;
    }
    for (auto& item : juce::StringArray::fromTokens (v["levelProfile"].toString(), ",", ""))
    {
        const auto f = juce::StringArray::fromTokens (item, ":", "");
        if (f.size() != 4) continue;
        s->levelProfile.freqs.push_back (f[0].getFloatValue());
        s->levelProfile.p50.push_back (f[1].getFloatValue());
        s->levelProfile.p90.push_back (f[2].getFloatValue());
        s->levelProfile.p99.push_back (f[3].getFloatValue());
    }
    for (const auto& c : v)
    {
        if (c.hasType ("FINDING"))
            s->findings.push_back ({ (FindingType) (int) c["type"], (double) c["severity"], (double) c["lo"], (double) c["hi"],
                                     (double) c["value"], c["text"].toString().toStdString() });
        else if (c.hasType ("RESONANCE"))
        {
            Resonance r;
            r.freqHz = c["freq"]; r.prominenceDb = c["prom"]; r.q = c["q"]; r.persistence = c["persistence"];
            s->resonances.push_back (r);
        }
    }
    {
        std::lock_guard<std::mutex> lock (mutex);
        summary = s;
        lastResult.reset(); // el resultado completo no se guarda; un nuevo Analyze lo regenera
    }
    if (onSummaryChanged) onSummaryChanged (getSummary(), true);
    phase = Phase::Done;
    message = juce::String::fromUTF8 ("Análisis restaurado del proyecto.");
    if (juce::MessageManager::existsAndIsCurrentThread())
        notify();
    else
    {
        std::weak_ptr<bool> weak = alive;
        juce::MessageManager::callAsync ([this, weak] { if (auto a = weak.lock(); a && *a) notify(); });
    }
}

} // namespace prism
