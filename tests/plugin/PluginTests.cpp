// Pruebas de integración del procesador completo (JUCE) + renderizado de la UI a PNG.
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <random>

#include <juce_audio_processors/juce_audio_processors.h>

#include "PluginEditor.h"
#include "PluginProcessor.h"
#include "core/CurveModel.h"
#include "core/Fft.h"
#include "analysis/WavReader.h"
#include "analysis/Loudness.h"

// ---------------- Contador global de asignaciones ----------------
static thread_local bool gTrack = false; // solo cuenta asignaciones del hilo que procesa
static std::atomic<long> gAllocs { 0 };
void* operator new (std::size_t n)
{
    if (gTrack)
        gAllocs.fetch_add (1, std::memory_order_relaxed);
    if (void* p = std::malloc (n == 0 ? 1 : n))
        return p;
    throw std::bad_alloc();
}
void* operator new[] (std::size_t n) { return operator new (n); }
void operator delete (void* p) noexcept { std::free (p); }
void operator delete[] (void* p) noexcept { std::free (p); }
void operator delete (void* p, std::size_t) noexcept { std::free (p); }
void operator delete[] (void* p, std::size_t) noexcept { std::free (p); }

using namespace prism;

namespace
{
int failures = 0;
#define EXPECT(c) do { if (! (c)) { ++failures; std::printf ("    FALLO línea %d: %s\n", __LINE__, #c); } } while (0)
void metric (const char* what, double v, const char* unit) { std::printf ("    · %-58s %14.6g %s\n", what, v, unit); }

void setParam (PrismQAudioProcessor& p, const juce::String& id, float value)
{
    auto* param = p.getState().getParameter (id);
    param->setValueNotifyingHost (param->convertTo0to1 (value));
}

void setBand (PrismQAudioProcessor& p, int b, FilterType t, float f, float g, float q, int slope = 1, Placement pl = Placement::Stereo)
{
    setParam (p, params::bandId (b, "type"), (float) (int) t);
    setParam (p, params::bandId (b, "freq"), f);
    setParam (p, params::bandId (b, "gain"), g);
    setParam (p, params::bandId (b, "q"), q);
    setParam (p, params::bandId (b, "slope"), (float) slope);
    setParam (p, params::bandId (b, "place"), (float) (int) pl);
    setParam (p, params::bandId (b, "on"), 1.0f);
}

void pump (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); }

void processSilence (PrismQAudioProcessor& p, int blocks, int blockSize)
{
    juce::AudioBuffer<float> buf (2, blockSize);
    juce::MidiBuffer midi;
    for (int i = 0; i < blocks; ++i)
    {
        buf.clear();
        p.processBlock (buf, midi);
    }
}

/** Espera a que el diseño de fondo y la carga del IR terminen (procesando silencio como un host). */
void settle (PrismQAudioProcessor& p, int blockSize)
{
    for (int i = 0; i < 40; ++i)
    {
        processSilence (p, 8, blockSize);
        pump (15);
    }
}

double sineGainDb (PrismQAudioProcessor& p, double fs, double freq, int blockSize)
{
    const int n = (int) fs;
    juce::AudioBuffer<float> buf (2, blockSize);
    juce::MidiBuffer midi;
    double peak = 0.0;
    for (int pos = 0; pos < n; pos += blockSize)
    {
        for (int i = 0; i < blockSize; ++i)
        {
            const float s = 0.25f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * freq * (pos + i) / fs);
            buf.setSample (0, i, s);
            buf.setSample (1, i, s);
        }
        p.processBlock (buf, midi);
        if (pos > n / 2)
            for (int i = 0; i < blockSize; ++i)
                peak = std::max (peak, (double) std::abs (buf.getSample (0, i)));
    }
    return juce::Decibels::gainToDecibels (peak / 0.25);
}

std::vector<double> impulseResponse (PrismQAudioProcessor& p, int length, int blockSize)
{
    std::vector<double> out;
    juce::AudioBuffer<float> buf (2, blockSize);
    juce::MidiBuffer midi;
    for (int pos = 0; pos < length; pos += blockSize)
    {
        buf.clear();
        if (pos == 0) { buf.setSample (0, 0, 1.0f); buf.setSample (1, 0, 1.0f); }
        p.processBlock (buf, midi);
        for (int i = 0; i < blockSize; ++i)
            out.push_back (buf.getSample (0, i));
    }
    return out;
}

BandArray readBands (PrismQAudioProcessor& p)
{
    params::Snapshotter s (p.getState());
    BandArray b {};
    s.readBands (b);
    return b;
}

// =====================================================================================
void testMinimumPhaseGainAcrossRatesAndBlocks()
{
    double worst = 0.0;
    for (double fs : { 44100.0, 48000.0, 88200.0, 96000.0, 192000.0 })
        for (int block : { 32, 441, 1024 })
        {
            PrismQAudioProcessor p;
            p.prepareToPlay (fs, block);
            setBand (p, 0, FilterType::Bell, 1000.0f, 6.0f, 1.0f);
            // Bloques del host mayores que el máximo anunciado: el motor debe trocearlos
            const double got = sineGainDb (p, fs, 1000.0, block == 1024 ? 4096 : block);
            worst = std::max (worst, std::abs (got - 6.0));
            p.releaseResources();
        }
    metric ("Ganancia medida Bell +6 dB (5 fs x 3 bloques), error máx.", worst, "dB");
    EXPECT (worst < 0.01);
}

void testIdentity()
{
    PrismQAudioProcessor p;
    p.prepareToPlay (48000.0, 256);
    juce::AudioBuffer<float> buf (2, 256), ref (2, 256);
    juce::MidiBuffer midi;
    juce::Random rng (7);
    bool exact = true;
    for (int b = 0; b < 200; ++b)
    {
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < 256; ++i)
                ref.setSample (ch, i, rng.nextFloat() * 2.0f - 1.0f);
        buf.makeCopyOf (ref);
        p.processBlock (buf, midi);
        for (int ch = 0; ch < 2; ++ch)
            exact &= std::memcmp (buf.getReadPointer (ch), ref.getReadPointer (ch), 256 * sizeof (float)) == 0;
    }
    std::printf ("    · Identidad bit a bit sin bandas (fase mínima): %s\n", exact ? "sí" : "NO");
    EXPECT (exact);
}

void testLinearPhaseLatencyAndResponse()
{
    const double fs = 48000.0;
    const int block = 512;
    PrismQAudioProcessor p;
    p.prepareToPlay (fs, block);
    setBand (p, 0, FilterType::Bell, 200.0f, 6.0f, 1.0f);
    setBand (p, 1, FilterType::HighShelf, 6000.0f, -4.0f, 0.7071f);
    setBand (p, 2, FilterType::LowCut, 40.0f, 0.0f, 0.7071f, 3);
    setParam (p, params::kPhaseMode, 1.0f);
    settle (p, block);

    const int reported = p.getLatencySamples();
    const int expected = p.getEngine().latencyFor (params::PhaseMode::Linear);
    const int N = 1 << 16;
    auto ir = impulseResponse (p, N, block);
    int peakIdx = 0;
    for (int i = 1; i < (int) ir.size(); ++i)
        if (std::abs (ir[(size_t) i]) > std::abs (ir[(size_t) peakIdx]))
            peakIdx = i;
    // Simetría alrededor de la latencia => fase lineal
    double asym = 0.0, energy = 0.0;
    for (int k = 1; k < expected; ++k)
    {
        asym += std::pow (ir[(size_t) (reported + k)] - ir[(size_t) (reported - k)], 2.0);
        energy += std::pow (ir[(size_t) (reported + k)], 2.0);
    }
    metric ("Latencia reportada al host", reported, "muestras");
    metric ("Pico de la respuesta al impulso medida", peakIdx, "muestras");
    metric ("Asimetría relativa del IR alrededor de la latencia", std::sqrt (asym / std::max (energy, 1e-30)), "");
    EXPECT (reported == expected);
    EXPECT (peakIdx == reported);
    EXPECT (std::sqrt (asym / energy) < 1e-3);

    // Magnitud vs. curva analítica
    std::vector<std::complex<double>> X ((size_t) N);
    for (int i = 0; i < N; ++i) X[(size_t) i] = ir[(size_t) i];
    prism::fft (X, false);
    CurveModel cm;
    cm.set (readBands (p), 1.0, fs);
    double worst = 0.0;
    for (int k = 1; k < N / 2; ++k)
    {
        const double f = fs * k / N;
        if (f < 60.0 || f > 20000.0) continue;
        worst = std::max (worst, std::abs (juce::Decibels::gainToDecibels (std::abs (X[(size_t) k]))
                                           - juce::Decibels::gainToDecibels (cm.totalMagnitude (f))));
    }
    metric ("Fase lineal en el procesador: error de magnitud 60 Hz–20 kHz", worst, "dB");
    EXPECT (worst < 0.1);

    // Original alineado: debe ser la entrada retrasada exactamente la latencia
    setParam (p, params::kOriginal, 1.0f);
    processSilence (p, 20, block);
    auto dry = impulseResponse (p, 2 * expected + block, block);
    double err = 0.0;
    for (int i = 0; i < (int) dry.size(); ++i)
        err = std::max (err, std::abs (dry[(size_t) i] - (i == expected ? 1.0 : 0.0)));
    metric ("Original en fase lineal: error vs. entrada retrasada", err, "");
    EXPECT (err < 1e-6);
}

void testMidSideLinearPhase()
{
    const double fs = 48000.0;
    PrismQAudioProcessor p;
    p.prepareToPlay (fs, 512);
    setBand (p, 0, FilterType::Bell, 1000.0f, 6.0f, 1.0f, 1, Placement::Side);
    setParam (p, params::kPhaseMode, 1.0f);
    settle (p, 512);
    // Señal Mid pura (L=R): una banda Side no debe cambiarla
    const double gainMid = sineGainDb (p, fs, 1000.0, 512);
    metric ("Banda Side +6 dB en fase lineal con señal Mid pura", gainMid, "dB");
    EXPECT (std::abs (gainMid) < 0.02);
}

void testStateRoundTrip()
{
    PrismQAudioProcessor a, b;
    setBand (a, 5, FilterType::Notch, 3456.0f, 0.0f, 7.5f, 2, Placement::Mid);
    setParam (a, params::kIntensity, 120.0f);
    setParam (a, params::kAutoGain, 1.0f);
    juce::MemoryBlock mb;
    a.getStateInformation (mb);
    b.setStateInformation (mb.getData(), (int) mb.getSize());
    bool same = true;
    for (auto* param : a.getParameters())
    {
        auto* pa = dynamic_cast<juce::RangedAudioParameter*> (param);
        auto* pb = b.getState().getParameter (pa->getParameterID());
        same &= std::abs (pa->getValue() - pb->getValue()) < 1e-6f;
    }
    std::printf ("    · Estado guardado/restaurado idéntico (%d parámetros): %s\n", (int) a.getParameters().size(), same ? "sí" : "NO");
    EXPECT (same);
}

void testNoAllocationsAndLongSession()
{
    const double fs = 48000.0;
    const int block = 256;
    PrismQAudioProcessor p;
    p.prepareToPlay (fs, block);
    for (int b = 0; b < 12; ++b)
        setBand (p, b, (FilterType) (b % 6), 40.0f * std::pow (1.6f, (float) b), (b % 2) ? 4.0f : -4.0f, 1.0f, b % 8,
                 (Placement) (b % 5));
    settle (p, block);

    std::mt19937 rng (11);
    std::uniform_real_distribution<float> u (0.0f, 1.0f);
    juce::AudioBuffer<float> buf (2, block);
    juce::MidiBuffer midi;
    const long blocks = (long) (10 * 60 * fs / block); // 10 minutos de audio
    long allocs = 0;
    bool finite = true;
    double cpuSec = 0.0;
    for (long i = 0; i < blocks; ++i)
    {
        // Automatización tipo host entre bloques (fuera del conteo de asignaciones)
        if (i % 50 == 0)
        {
            const int b = (int) (u (rng) * 12);
            setParam (p, params::bandId (b, "freq"), 30.0f * std::pow (600.0f, u (rng)));
            setParam (p, params::bandId (b, "gain"), -12.0f + 24.0f * u (rng));
            setParam (p, params::bandId (b, "q"), 0.3f + 6.0f * u (rng));
        }
        if (i % 20000 == 0)
            setParam (p, params::kPhaseMode, (i / 20000) % 2 ? 1.0f : 0.0f);
        if (i % 4000 == 0)
            pump (1);
        for (int ch = 0; ch < 2; ++ch)
            for (int s = 0; s < block; ++s)
                buf.setSample (ch, s, 0.2f * (u (rng) * 2.0f - 1.0f));

        gAllocs = 0;
        gTrack = true;
        const auto t0 = std::chrono::steady_clock::now();
        p.processBlock (buf, midi);
        cpuSec += std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        gTrack = false;
        allocs += gAllocs.load();

        for (int ch = 0; ch < 2; ++ch)
            for (int s = 0; s < block; ++s)
                finite &= std::isfinite (buf.getSample (ch, s));
    }
    metric ("Sesión de 10 min con automatización: asignaciones en processBlock", (double) allocs, "");
    metric ("Sesión de 10 min: CPU media del hilo de audio (% de un núcleo)", 100.0 * cpuSec / 600.0, "%");
    metric ("Diseños FIR/auto gain completados en segundo plano", p.getDesignWorker().getDesignCount(), "");
    std::printf ("    · Salida finita durante toda la sesión: %s\n", finite ? "sí" : "NO");
    EXPECT (finite);
    EXPECT (allocs == 0);
}

void testManyInstances()
{
    const double fs = 48000.0;
    constexpr int kInstances = 16;
    std::vector<std::unique_ptr<PrismQAudioProcessor>> procs;
    for (int i = 0; i < kInstances; ++i)
    {
        procs.push_back (std::make_unique<PrismQAudioProcessor>());
        auto& p = *procs.back();
        p.prepareToPlay (fs, 512);
        for (int b = 0; b < 8; ++b)
            setBand (p, b, FilterType::Bell, 80.0f * std::pow (1.9f, (float) b), 3.0f, 1.0f);
        if (i % 4 == 0)
            setParam (p, params::kPhaseMode, 1.0f);
    }
    for (int i = 0; i < 30; ++i) { for (auto& p : procs) processSilence (*p, 4, 512); pump (10); }

    juce::AudioBuffer<float> buf (2, 512);
    juce::MidiBuffer midi;
    juce::Random rng (3);
    const int blocks = (int) (5 * fs / 512);
    const auto t0 = std::chrono::steady_clock::now();
    for (int k = 0; k < blocks; ++k)
        for (auto& p : procs)
        {
            for (int ch = 0; ch < 2; ++ch)
                for (int s = 0; s < 512; ++s)
                    buf.setSample (ch, s, rng.nextFloat() * 0.2f - 0.1f);
            p->processBlock (buf, midi);
        }
    const double sec = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
    metric ("16 instancias (4 en fase lineal), CPU (% de un núcleo)", 100.0 * sec / 5.0, "%");
    EXPECT (sec / 5.0 < 1.0);
}

void testHostBypassKeepsLatency()
{
    PrismQAudioProcessor p;
    p.prepareToPlay (48000.0, 512);
    setParam (p, params::kPhaseMode, 1.0f);
    settle (p, 512);
    const int L = p.getLatencySamples();
    juce::AudioBuffer<float> buf (2, 512);
    juce::MidiBuffer midi;
    int found = -1;
    for (int pos = 0; pos < L + 1024; pos += 512)
    {
        buf.clear();
        if (pos == 0) buf.setSample (0, 0, 1.0f);
        p.processBlockBypassed (buf, midi);
        for (int i = 0; i < 512; ++i)
            if (buf.getSample (0, i) == 1.0f) found = pos + i;
    }
    metric ("Bypass del host: posición del impulso (debe = latencia)", found, "muestras");
    EXPECT (found == L);
}

/** Hi-hat sintético (ruido filtrado por encima de 6 kHz, 8 golpes por segundo). */
std::vector<float> synthHats (double fs, double sec)
{
    std::vector<float> x ((size_t) (sec * fs));
    juce::Random rng (5);
    double hp = 0, prev = 0;
    for (size_t i = 0; i < x.size(); ++i)
    {
        const double t = std::fmod ((double) i / fs, 0.125);
        const double w = rng.nextFloat() * 2.0 - 1.0;
        hp = 0.2 * (hp + w - prev); // pasa-altos de un polo (~7 kHz a 48 kHz)
        prev = w;
        x[i] = (float) (0.8 * hp * std::exp (-t * 60.0));
    }
    return x;
}

void feed (PrismQAudioProcessor& p, const std::vector<float>& l, const std::vector<float>& r, int block, long& allocs)
{
    juce::AudioBuffer<float> buf (2, block);
    juce::MidiBuffer midi;
    for (size_t pos = 0; pos + (size_t) block <= l.size(); pos += (size_t) block)
    {
        for (int i = 0; i < block; ++i)
        {
            buf.setSample (0, i, l[pos + (size_t) i]);
            buf.setSample (1, i, r.empty() ? l[pos + (size_t) i] : r[pos + (size_t) i]);
        }
        gAllocs = 0;
        gTrack = true;
        p.processBlock (buf, midi);
        gTrack = false;
        allocs += gAllocs.load();
        if ((pos / (size_t) block) % 40 == 0) pump (1);
    }
}

bool waitForAnalysis (PrismQAudioProcessor& p, int timeoutMs)
{
    using P = prism::AnalysisController::Phase;
    const auto t0 = juce::Time::getMillisecondCounter();
    while (juce::Time::getMillisecondCounter() - t0 < (juce::uint32) timeoutMs)
    {
        pump (20);
        const auto ph = p.getAnalysis().getPhase();
        if (ph == P::Done || ph == P::Error) return ph == P::Done;
    }
    return false;
}

void testAnalyzeFlow()
{
    using P = prism::AnalysisController::Phase;
    const double fs = 48000.0;
    PrismQAudioProcessor p;
    p.prepareToPlay (fs, 512);
    auto hats = synthHats (fs, 22.0);
    long allocs = 0;
    p.getAnalysis().startListening();
    EXPECT (p.getAnalysis().getPhase() == P::Listening);
    feed (p, hats, {}, 512, allocs);
    std::printf ("    · tras alimentar: fase %d, rec %.1f s, activo %.1f s, estado grabador %d\n", (int) p.getAnalysis().getPhase(),
                 p.getRecorder().recordedSeconds(), p.getRecorder().activeSeconds(), p.getRecorder().getState());
    const bool done = waitForAnalysis (p, 60000);
    std::printf ("    · tras esperar: fase %d, mensaje: %s\n", (int) p.getAnalysis().getPhase(), p.getAnalysis().getMessage().toRawUTF8());
    EXPECT (done);
    auto s = p.getAnalysis().getSummary();
    EXPECT (s != nullptr);
    if (s)
        std::printf ("    · Detectado: %s (confianza %.2f), %.1f s analizados en %.2f s\n",
                     prism::analysis::instrumentName (s->detected), s->confidence, s->durationSec, s->processingSec);
    EXPECT (s && s->detected == prism::analysis::Instrument::HiHat);
    metric ("Asignaciones en processBlock durante la escucha", (double) allocs, "");
    EXPECT (allocs == 0);

    // Corrección manual + guardado y restauración en el proyecto
    p.getAnalysis().setOverride (prism::analysis::Instrument::Percussion);
    juce::MemoryBlock mb;
    p.getStateInformation (mb);
    PrismQAudioProcessor q;
    q.setStateInformation (mb.getData(), (int) mb.getSize());
    pump (50);
    auto r = q.getAnalysis().getSummary();
    EXPECT (r != nullptr);
    EXPECT (r && r->detected == s->detected && r->userOverride && *r->userOverride == prism::analysis::Instrument::Percussion);
    EXPECT (r && std::abs (r->lufs - s->lufs) < 0.01 && r->findings.size() == s->findings.size());
    std::printf ("    · Análisis y corrección restaurados desde el proyecto: %s\n", r ? "sí" : "NO");

    // Sin audio: el usuario pulsa y vuelve a pulsar sin reproducir → mensaje de error claro, sin bloquearse
    PrismQAudioProcessor idle;
    idle.prepareToPlay (fs, 512);
    idle.getAnalysis().startListening();
    pump (200);
    idle.getAnalysis().stopListening();
    pump (1000);
    EXPECT (idle.getAnalysis().getPhase() == P::Error);
    std::printf ("    · Sin reproducción: \"%s\"\n", idle.getAnalysis().getMessage().toRawUTF8());
}


std::vector<float> pinkWithResonance (double fs, double sec, unsigned seed)
{
    std::vector<float> x ((size_t) (sec * fs));
    juce::Random rng ((juce::int64) seed);
    double b0 = 0, b1 = 0, b2 = 0, b3 = 0, b4 = 0, b5 = 0, b6 = 0;
    for (size_t i = 0; i < x.size(); ++i)
    {
        const double w = rng.nextFloat() * 2.0 - 1.0;
        b0 = 0.99886 * b0 + w * 0.0555179; b1 = 0.99332 * b1 + w * 0.0750759; b2 = 0.96900 * b2 + w * 0.1538520;
        b3 = 0.86650 * b3 + w * 0.3104856; b4 = 0.55000 * b4 + w * 0.5329522; b5 = -0.7616 * b5 - w * 0.0168980;
        const double pink = (b0 + b1 + b2 + b3 + b4 + b5 + b6 + w * 0.5362) * 0.06;
        b6 = w * 0.115926;
        x[i] = (float) (pink + 0.03 * std::sin (2.0 * juce::MathConstants<double>::pi * 1300.0 * (double) i / fs));
    }
    return x;
}

/** Procesa 'x' escuchando la posición indicada y devuelve la sonoridad integrada de la salida (LUFS). */
double outputLufs (PrismQAudioProcessor& p, const std::vector<float>& x, double fs, long& allocs)
{
    juce::AudioBuffer<float> buf (2, 512);
    juce::MidiBuffer midi;
    std::vector<float> outL, outR;
    for (size_t pos = 0; pos + 512 <= x.size(); pos += 512)
    {
        for (int i = 0; i < 512; ++i) { buf.setSample (0, i, x[pos + (size_t) i]); buf.setSample (1, i, x[pos + (size_t) i]); }
        gAllocs = 0;
        gTrack = true;
        p.processBlock (buf, midi);
        gTrack = false;
        allocs += gAllocs.load();
        if (pos > (size_t) fs) // descarta el primer segundo (transición suavizada)
            for (int i = 0; i < 512; ++i) { outL.push_back (buf.getSample (0, i)); outR.push_back (buf.getSample (1, i)); }
    }
    return prism::analysis::measureLoudness (outL, outR, fs).integratedLufs;
}

void testProposals()
{
    const double fs = 48000.0;
    PrismQAudioProcessor p;
    p.prepareToPlay (fs, 512);
    auto& props = p.getProposals();
    const auto noise = pinkWithResonance (fs, 22.0, 11);
    long allocs = 0;
    p.getAnalysis().startListening();
    feed (p, noise, {}, 512, allocs);
    EXPECT (waitForAnalysis (p, 60000));
    p.getAnalysis().setOverride (prism::analysis::Instrument::FemaleVocal);
    EXPECT (props.waitForGeneration (10000));
    pump (50);
    auto set = props.getSet();
    EXPECT (set != nullptr && set->valid);
    if (! set) return;
    metric ("Generación de las tres propuestas", 1000.0 * set->processingSec, "ms");
    metric ("Distancia mínima entre propuestas", set->minDistanceDb, "dB");
    for (const auto& c : set->candidates)
        std::printf ("    · %s %s: %d bandas, sonoridad %+.2f dB — %s\n", c.key.c_str(), c.name.c_str(), c.numBands,
                     c.loudnessChangeDb, c.description.c_str());
    EXPECT (set->candidates[1].name == "Cálida");

    // Igual sonoridad: cada propuesta suena (medido con BS.1770) como el Original
    const auto test = pinkWithResonance (fs, 12.0, 23);
    long listenAllocs = 0;
    props.listen (prism::CompareSlots::kOriginal);
    settle (p, 512);
    const double ref = outputLufs (p, test, fs, listenAllocs);
    metric ("Original", ref, "LUFS");
    double worst = 0;
    for (int s = 1; s <= 3; ++s)
    {
        props.listen (s);
        settle (p, 512);
        const double l = outputLufs (p, test, fs, listenAllocs);
        const auto& c = set->candidates[(size_t) props.candidateForDisplay (s)];
        std::printf ("    · %s: %.2f LUFS con compensación (sin ella cambiaría %+.2f dB)\n", c.key.c_str(), l, c.loudnessChangeDb);
        worst = std::max (worst, std::abs (l - ref));
    }
    metric ("Peor diferencia de sonoridad frente al Original", worst, "LU");
    EXPECT (worst < 0.5);
    metric ("Asignaciones en processBlock durante la comparación", (double) listenAllocs, "");
    EXPECT (listenAllocs == 0);

    // Aplicar B: las bandas pasan a los parámetros, se deja de comparar y se puede deshacer
    props.listen (2);
    props.apply (2);
    pump (300);
    EXPECT (p.getCompare().selection() == prism::CompareSlots::kOff);
    const auto applied = readBands (p);
    const auto& cb = set->candidates[1].bands;
    bool same = true;
    for (int b = 0; b < kMaxBands; ++b)
    {
        same = same && applied[(size_t) b].enabled == cb[(size_t) b].enabled;
        if (cb[(size_t) b].enabled)
            same = same && applied[(size_t) b].type == cb[(size_t) b].type
                   && std::abs (applied[(size_t) b].gainDb - cb[(size_t) b].gainDb) < 0.02
                   && std::abs (std::log (applied[(size_t) b].freqHz / cb[(size_t) b].freqHz)) < 0.002;
    }
    EXPECT (same);
    std::printf ("    · Propuesta B aplicada a las bandas: %s\n", same ? "idéntica" : "DIFERENTE");
    p.getUndoManager().undo();
    pump (300);
    int onAfterUndo = 0;
    for (const auto& b : readBands (p)) onAfterUndo += b.enabled ? 1 : 0;
    EXPECT (onAfterUndo == 0);
    p.getUndoManager().redo();
    pump (300);
    int onAfterRedo = 0;
    for (const auto& b : readBands (p)) onAfterRedo += b.enabled ? 1 : 0;
    EXPECT (onAfterRedo == set->candidates[1].numBands);
    std::printf ("    · Deshacer: %d bandas activas · Rehacer: %d bandas activas\n", onAfterUndo, onAfterRedo);

    // Comparación a ciegas: la posición mostrada suena con la propuesta asignada y el voto se guarda
    props.setBlind (true);
    props.listen (1);
    const int hidden = props.candidateForDisplay (1);
    EXPECT (p.getCompare().selection() == hidden + 1);
    props.apply (1);
    EXPECT (props.isRevealed());
    EXPECT (props.getBlindVotes()[(size_t) hidden] == 1);
    juce::MemoryBlock mb;
    p.getStateInformation (mb);
    PrismQAudioProcessor q;
    q.setStateInformation (mb.getData(), (int) mb.getSize());
    pump (50);
    EXPECT (q.getProposals().getBlindVotes()[(size_t) hidden] == 1);
    EXPECT (q.getProposals().waitForGeneration (10000));
    pump (50);
    EXPECT (q.getProposals().getSet() != nullptr);
    std::printf ("    · Voto a ciegas guardado en el proyecto y propuestas regeneradas al cargarlo: %s\n",
                 q.getProposals().getSet() != nullptr ? "sí" : "NO");
}

int renderUi (const juce::File& out, const char* wavPath, int listenSlot = -1, bool simple = false)
{
    PrismQAudioProcessor p;
    p.prepareToPlay (48000.0, 512);
    setBand (p, 0, FilterType::LowCut, 32.0f, 0.0f, 0.7071f, 3);
    setBand (p, 1, FilterType::LowShelf, 110.0f, 2.5f, 0.7071f);
    setBand (p, 2, FilterType::Bell, 320.0f, -3.5f, 1.6f);
    setBand (p, 3, FilterType::Bell, 2800.0f, 2.0f, 0.9f);
    setBand (p, 4, FilterType::Notch, 5200.0f, 0.0f, 9.0f);
    setBand (p, 5, FilterType::HighShelf, 11000.0f, 3.0f, 0.7071f);
    setParam (p, params::kAutoGain, 1.0f);

    if (wavPath != nullptr)
    {
        std::vector<float> l, r;
        double fs = 0;
        if (prism::analysis::readWav (wavPath, l, r, fs))
        {
            p.prepareToPlay (fs, 512);
            long allocs = 0;
            p.getAnalysis().startListening();
            if (l.size() > (size_t) (20 * fs)) { l.resize ((size_t) (20 * fs)); if (! r.empty()) r.resize (l.size()); }
            feed (p, l, r, 512, allocs);
            p.getAnalysis().stopListening();
            waitForAnalysis (p, 60000);
            std::printf ("Análisis para la captura: %s\n", p.getAnalysis().getMessage().toRawUTF8());
            p.getProposals().waitForGeneration (20000);
            pump (100);
            // Sin bandas previas: la captura muestra el flujo real (curva plana hasta aplicar una propuesta)
            for (int b = 0; b < kMaxBands; ++b) setParam (p, params::bandId (b, "on"), 0.0f);
            setParam (p, params::kAutoGain, 0.0f);
            if (simple) p.getState().state.setProperty ("uiSimple", true, nullptr);
        }
    }
    std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
    if (listenSlot >= 0) p.getProposals().listen (listenSlot);
    // Ruido rosado aproximado (filtro de Paul Kellet) para poblar el analizador
    juce::AudioBuffer<float> buf (2, 512);
    juce::MidiBuffer midi;
    juce::Random rng (1);
    float b0 = 0, b1 = 0, b2 = 0, b3 = 0, b4 = 0, b5 = 0, b6 = 0;
    for (int k = 0; k < 200; ++k)
    {
        for (int i = 0; i < 512; ++i)
        {
            const float w = rng.nextFloat() * 2.0f - 1.0f;
            b0 = 0.99886f * b0 + w * 0.0555179f; b1 = 0.99332f * b1 + w * 0.0750759f; b2 = 0.96900f * b2 + w * 0.1538520f;
            b3 = 0.86650f * b3 + w * 0.3104856f; b4 = 0.55000f * b4 + w * 0.5329522f; b5 = -0.7616f * b5 - w * 0.0168980f;
            const float pink = (b0 + b1 + b2 + b3 + b4 + b5 + b6 + w * 0.5362f) * 0.05f;
            b6 = w * 0.115926f;
            buf.setSample (0, i, pink);
            buf.setSample (1, i, pink);
        }
        p.processBlock (buf, midi);
        if (k % 4 == 0) pump (16);
    }
    if (wavPath == nullptr)
        for (auto* child : ed->getChildren())
            if (auto* graph = dynamic_cast<prism::EqGraph*> (child))
                graph->setSelectedBand (2);
    pump (200);
    ed->setSize (1240, 800);
    auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.5f);
    juce::PNGImageFormat png;
    out.deleteFile();
    juce::FileOutputStream os (out);
    const bool ok = png.writeImageToStream (img, os);
    std::printf ("UI renderizada en %s (%dx%d): %s\n", out.getFullPathName().toRawUTF8(), img.getWidth(), img.getHeight(), ok ? "ok" : "error");
    ed.reset();
    return ok ? 0 : 1;
}
} // namespace

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;

    if (argc > 2 && juce::String (argv[1]) == "savestate")
    {
        // Genera una sesión de referencia (usada como fichero de compatibilidad en versiones posteriores)
        PrismQAudioProcessor p;
        p.prepareToPlay (48000.0, 512);
        setBand (p, 0, FilterType::LowCut, 45.0f, 0.0f, 0.7071f, 2);
        setBand (p, 1, FilterType::Bell, 320.0f, -3.5f, 1.6f);
        setBand (p, 2, FilterType::HighShelf, 9000.0f, 2.0f, 0.7071f, 1, Placement::Mid);
        setBand (p, 5, FilterType::Notch, 5200.0f, 0.0f, 9.0f);
        setParam (p, params::kIntensity, 80.0f);
        setParam (p, params::kOutGain, -1.5f);
        setParam (p, params::kAutoGain, 1.0f);
        const auto noise = pinkWithResonance (48000.0, 22.0, 3);
        long allocs = 0;
        p.getAnalysis().startListening();
        feed (p, noise, {}, 512, allocs);
        waitForAnalysis (p, 60000);
        p.getProposals().waitForGeneration (10000);
        pump (100);
        juce::MemoryBlock mb;
        p.getStateInformation (mb);
        juce::File (juce::File::getCurrentWorkingDirectory().getChildFile (argv[2])).replaceWithData (mb.getData(), mb.getSize());
        std::printf ("Estado guardado (%d bytes)\n", (int) mb.getSize());
        return 0;
    }
    if (argc > 2 && juce::String (argv[1]) == "render")
        return renderUi (juce::File::getCurrentWorkingDirectory().getChildFile (argv[2]), argc > 3 ? argv[3] : nullptr,
                         argc > 4 ? juce::String (argv[4]).getIntValue() : -1, argc > 5 && juce::String (argv[5]) == "simple");

    struct T { const char* name; void (*fn)(); };
    const T tests[] = {
        { "MinimumPhase_GainAcrossRatesAndBlocks", testMinimumPhaseGainAcrossRatesAndBlocks },
        { "Identity_BitExact", testIdentity },
        { "LinearPhase_LatencyResponseOriginal", testLinearPhaseLatencyAndResponse },
        { "LinearPhase_MidSide", testMidSideLinearPhase },
        { "State_RoundTrip", testStateRoundTrip },
        { "HostBypass_KeepsLatency", testHostBypassKeepsLatency },
        { "ManyInstances_Cpu", testManyInstances },
        { "LongSession_NoAllocations", testNoAllocationsAndLongSession },
        { "Analysis_RecordAnalyzeRestore", testAnalyzeFlow },
        { "Proposals_CompareApplyUndoBlind", testProposals },
    };
    for (auto& t : tests)
    {
        if (argc > 1 && juce::String (t.name).indexOf (argv[1]) < 0)
            continue;
        const int before = failures;
        std::printf ("[ RUN  ] %s\n", t.name);
        const auto t0 = std::chrono::steady_clock::now();
        t.fn();
        std::printf ("[ %s ] %s (%.0f ms)\n", failures == before ? " OK " : "FAIL", t.name,
                     std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t0).count());
    }
    std::printf ("\n%d fallos\n", failures);
    return failures == 0 ? 0 : 1;
}
