// Pruebas de integración del procesador completo (JUCE) + renderizado de la UI a PNG.
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <random>
#include <thread>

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
// Variantes nothrow: deben ir al mismo asignador que las anteriores (std::stable_sort, p. ej., usa
// new(nothrow) para su búfer temporal y lo libera con delete); antes quedaban fuera del contador y ASan
// detectaba la mezcla de asignadores.
void* operator new (std::size_t n, const std::nothrow_t&) noexcept
{
    if (gTrack)
        gAllocs.fetch_add (1, std::memory_order_relaxed);
    return std::malloc (n == 0 ? 1 : n);
}
void* operator new[] (std::size_t n, const std::nothrow_t& t) noexcept { return operator new (n, t); }
void operator delete (void* p, const std::nothrow_t&) noexcept { std::free (p); }
void operator delete[] (void* p, const std::nothrow_t&) noexcept { std::free (p); }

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

// ============================ Fase 4 ============================
void testLegacySession()
{
    // Sesión guardada con la versión de la Fase 3 (fichero real generado antes de los cambios)
    juce::MemoryBlock mb;
    const juce::File f (PRISM_TEST_DATA_DIR "/state_phase3.bin");
    EXPECT (f.loadFileAsData (mb));
    PrismQAudioProcessor p;
    p.prepareToPlay (48000.0, 512);
    p.setStateInformation (mb.getData(), (int) mb.getSize());
    pump (100);
    const auto b = readBands (p);
    EXPECT (b[0].enabled && b[0].type == FilterType::LowCut && std::abs (b[0].freqHz - 45.0) < 0.1 && b[0].slope == 2);
    EXPECT (b[1].enabled && b[1].type == FilterType::Bell && std::abs (b[1].gainDb + 3.5) < 0.01 && std::abs (b[1].q - 1.6) < 0.01);
    EXPECT (b[2].enabled && b[2].type == FilterType::HighShelf && b[2].placement == Placement::Mid);
    EXPECT (b[5].enabled && b[5].type == FilterType::Notch);
    int active = 0;
    for (int i = 0; i < kMaxBands; ++i) active += p.getState().getRawParameterValue (params::bandId (i, "active"))->load() > 0.5f ? 1 : 0;
    EXPECT (active == kMaxBands); // el parámetro nuevo toma su valor por defecto
    EXPECT (std::abs (p.getState().getRawParameterValue (params::kIntensity)->load() - 80.0f) < 0.01f);
    EXPECT (std::abs (p.getState().getRawParameterValue (params::kOutGain)->load() + 1.5f) < 0.01f);
    EXPECT (p.getAnalysis().getSummary() != nullptr);
    EXPECT (p.getProposals().waitForGeneration (10000));
    pump (50);
    EXPECT (p.getProposals().getSet() != nullptr);
    for (int i = 0; i < kMaxBands; ++i) EXPECT (! p.getProposals().isLocked (i));
    long allocs = 0;
    feed (p, pinkWithResonance (48000.0, 2.0, 9), {}, 512, allocs);
    EXPECT (allocs == 0);
    std::printf ("    · Sesión de la Fase 3: 4 bandas, intensidad 80 %%, salida −1,5 dB, análisis y propuestas restaurados\n");
}

void testGraphDragIsOneUndoStep()
{
    // Interacción real con el gráfico: un arrastre con 120 movimientos = una sola acción de deshacer
    PrismQAudioProcessor p;
    p.prepareToPlay (48000.0, 512);
    setBand (p, 0, FilterType::Bell, 1000.0f, 0.0f, 1.0f);
    pump (300);
    p.getUndoManager().clearUndoHistory();
    std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
    ed->setSize (1240, 800);
    prism::EqGraph* graph = nullptr;
    for (auto* c : ed->getChildren()) if (auto* g = dynamic_cast<prism::EqGraph*> (c)) graph = g;
    EXPECT (graph != nullptr);
    if (! graph) return;
    pump (100);
    auto src = juce::Desktop::getInstance().getMainMouseSource();
    const auto start = graph->getNodePosition (0);
    auto ev = [&] (juce::Point<float> pos, juce::ModifierKeys mods, bool dragged)
    {
        return juce::MouseEvent (src, pos, mods, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, graph, graph, juce::Time::getCurrentTime(),
                                 start, juce::Time::getCurrentTime(), 1, dragged);
    };
    const auto left = juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier);
    graph->mouseDown (ev (start, left, false));
    for (int i = 1; i <= 120; ++i)
    {
        graph->mouseDrag (ev (start + juce::Point<float> ((float) i, (float) -i * 0.5f), left, true));
        if (i % 10 == 0) pump (25); // el host y el APVTS siguen funcionando durante el arrastre
    }
    graph->mouseUp (ev (start + juce::Point<float> (120.0f, -60.0f), {}, true));
    pump (300);
    const auto moved = readBands (p)[0];
    metric ("Frecuencia tras el arrastre", moved.freqHz, "Hz");
    metric ("Ganancia tras el arrastre", moved.gainDb, "dB");
    EXPECT (moved.freqHz > 1300.0 && moved.gainDb > 2.0);
    const int steps = p.getUndoManager().getUndoDescriptions().size();
    metric ("Acciones de deshacer registradas por el arrastre", steps, "");
    EXPECT (steps == 1);
    p.getUndoManager().undo();
    pump (300);
    const auto back = readBands (p)[0];
    EXPECT (std::abs (back.freqHz - 1000.0) < 0.5 && std::abs (back.gainDb) < 0.01);

    // Ctrl + arrastre: solo ganancia; Shift: ajuste fino (×0,2)
    const auto ctrl = juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier | juce::ModifierKeys::commandModifier);
    const auto s2 = graph->getNodePosition (0);
    graph->mouseDown (ev (s2, ctrl, false));
    graph->mouseDrag (ev (s2 + juce::Point<float> (200.0f, -40.0f), ctrl, true));
    graph->mouseUp (ev (s2 + juce::Point<float> (200.0f, -40.0f), {}, true));
    pump (100);
    EXPECT (std::abs (readBands (p)[0].freqHz - 1000.0) < 0.5 && readBands (p)[0].gainDb > 1.0);

    // Selección múltiple: dos bandas se mueven juntas y en una sola acción
    setBand (p, 1, FilterType::Bell, 300.0f, -2.0f, 1.0f);
    pump (300);
    p.getUndoManager().clearUndoHistory();
    const auto shift = juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier | juce::ModifierKeys::shiftModifier);
    const auto n0 = graph->getNodePosition (0), n1 = graph->getNodePosition (1);
    graph->mouseDown (ev (n0, left, false));
    graph->mouseUp (ev (n0, {}, false));
    graph->mouseDown (ev (n1, shift, false));
    graph->mouseUp (ev (n1, {}, false));
    EXPECT (graph->isBandSelected (0) && graph->isBandSelected (1));
    const float g0 = (float) readBands (p)[0].gainDb, g1 = (float) readBands (p)[1].gainDb;
    graph->mouseDown (ev (n1, left, false));
    graph->mouseDrag (ev (n1 + juce::Point<float> (0.0f, -30.0f), left, true));
    graph->mouseUp (ev (n1 + juce::Point<float> (0.0f, -30.0f), {}, true));
    pump (300);
    const double d0 = readBands (p)[0].gainDb - g0, d1 = readBands (p)[1].gainDb - g1;
    metric ("Selección múltiple: cambio de ganancia banda 1 / banda 2", d0, "dB");
    EXPECT (d0 > 0.5 && std::abs (d0 - d1) < 0.05);
    EXPECT (p.getUndoManager().getUndoDescriptions().size() == 1);

    // Rueda: una ráfaga = una acción
    p.getUndoManager().clearUndoHistory();
    juce::MouseWheelDetails w { 0.0f, 0.1f, false, false, false };
    for (int i = 0; i < 6; ++i) graph->mouseWheelMove (ev (graph->getNodePosition (0), {}, false), w);
    pump (300);
    EXPECT (p.getUndoManager().getUndoDescriptions().size() == 1);
    ed.reset();
}

void testLocksAndCustomisation()
{
    const double fs = 48000.0;
    PrismQAudioProcessor p;
    p.prepareToPlay (fs, 512);
    auto& props = p.getProposals();
    // El usuario fija un realce de 3 kHz en la banda 6 y lo bloquea antes de analizar
    setBand (p, 5, FilterType::Bell, 3000.0f, 4.0f, 1.0f);
    props.setLocked (5, true);
    long allocs = 0;
    p.getAnalysis().startListening();
    feed (p, pinkWithResonance (fs, 22.0, 4), {}, 512, allocs);
    EXPECT (waitForAnalysis (p, 60000));
    p.getAnalysis().setOverride (prism::analysis::Instrument::FemaleVocal);
    EXPECT (props.waitForGeneration (10000));
    pump (100);
    EXPECT (props.getSet() != nullptr);
    if (! props.getSet()) return;

    // Aplicar A: la banda bloqueada no cambia
    props.apply (1);
    pump (200);
    auto b = readBands (p);
    EXPECT (b[5].enabled && std::abs (b[5].gainDb - 4.0) < 0.01 && std::abs (b[5].freqHz - 3000.0) < 0.5);
    EXPECT (props.getActiveCandidate() == 0 && ! props.isModified());

    // Personalizar A, cambiar a B y volver a A: la versión personalizada se conserva
    int edited = -1;
    for (int i = 0; i < kMaxBands && edited < 0; ++i) if (b[(size_t) i].enabled && i != 5 && typeHasGain (b[(size_t) i].type)) edited = i;
    if (edited < 0) { setBand (p, 10, FilterType::Bell, 800.0f, 0.0f, 1.0f); edited = 10; }
    p.getUndoManager().beginNewTransaction ("edit");
    setParam (p, params::bandId (edited, "gain"), (float) b[(size_t) edited].gainDb + 2.5f);
    pump (100);
    EXPECT (props.isModified() && props.isBandModified (edited));
    const auto customised = readBands (p);
    props.apply (2);
    pump (100);
    EXPECT (props.getActiveCandidate() == 1 && props.hasCustomVersion (0));
    props.apply (1);
    pump (100);
    EXPECT (std::abs (readBands (p)[(size_t) edited].gainDb - customised[(size_t) edited].gainDb) < 0.02);
    EXPECT (props.isModified());
    std::printf ("    · Versión personalizada de A conservada al pasar por B: %s\n", props.isModified() ? "sí" : "NO");

    // Comparar tu versión con el original a igual sonoridad
    const auto test = pinkWithResonance (fs, 10.0, 31);
    long la = 0;
    props.listen (prism::CompareSlots::kOriginal);
    settle (p, 512);
    const double ref = outputLufs (p, test, fs, la);
    props.listen (prism::CompareSlots::kCurrent);
    settle (p, 512);
    const double yours = outputLufs (p, test, fs, la);
    metric ("Tu versión frente al Original (igual sonoridad)", yours - ref, "LU");
    EXPECT (std::abs (yours - ref) < 0.5);
    EXPECT (la == 0);
    props.listen (prism::CompareSlots::kOff);

    // Restaurar una banda y toda la propuesta (deshacibles)
    props.restoreBand (edited);
    pump (100);
    EXPECT (! props.isBandModified (edited));
    p.getUndoManager().undo();
    pump (300);
    EXPECT (props.isBandModified (edited));
    props.restoreAll();
    pump (100);
    EXPECT (! props.isModified() && ! props.hasCustomVersion (0));

    // Persistencia: bloqueo, propuesta aplicada (referencia) y versión personalizada
    p.getUndoManager().beginNewTransaction ("edit2");
    setParam (p, params::bandId (edited, "gain"), (float) customised[(size_t) edited].gainDb);
    setParam (p, params::bandId (edited, "on"), 1.0f);
    pump (100);
    EXPECT (props.isModified());
    props.apply (3); // guarda la personalización de A
    pump (100);
    EXPECT (props.hasCustomVersion (0));
    juce::MemoryBlock mb;
    p.getStateInformation (mb);
    PrismQAudioProcessor q;
    q.setStateInformation (mb.getData(), (int) mb.getSize());
    pump (100);
    EXPECT (q.getProposals().isLocked (5));
    EXPECT (q.getProposals().getActiveCandidate() == 2 && q.getProposals().getAppliedOriginal().has_value());
    EXPECT (q.getProposals().hasCustomVersion (0));
    std::printf ("    · Bloqueos, propuesta aplicada y versiones personalizadas restaurados del proyecto\n");
}

void testAudition()
{
    for (double fs : { 44100.0, 96000.0 })
    {
        PrismQAudioProcessor p;
        p.prepareToPlay (fs, 256);
        setBand (p, 0, FilterType::Bell, 1000.0f, 6.0f, 2.0f);
        settle (p, 256);
        auto level = [&] (double freq)
        {
            p.setAuditionBand (0);
            settle (p, 256);
            const double g = sineGainDb (p, fs, freq, 256);
            p.setAuditionBand (-1);
            settle (p, 256);
            return g;
        };
        const double atBand = level (1000.0), below = level (100.0), above = level (10000.0);
        const double normal = sineGainDb (p, fs, 1000.0, 256);
        std::printf ("    · %.0f Hz: banda +6 dB @1 kHz; solo → 1 kHz %+.2f dB (sin solo %+.2f dB), 100 Hz %+.1f dB, 10 kHz %+.1f dB\n",
                     fs, atBand, normal, below, above);
        // El solo no sube el volumen por encima de lo que ya suena y aísla la región
        EXPECT (atBand <= normal + 0.05);
        EXPECT (below < -20.0 && above < -20.0);
    }
    // Activar y desactivar el solo con una sinusoide sonando: sin saltos (derivada máxima acotada)
    const double fs = 48000.0;
    PrismQAudioProcessor p;
    p.prepareToPlay (fs, 128);
    setBand (p, 0, FilterType::Bell, 2000.0f, 3.0f, 1.0f);
    settle (p, 128);
    juce::AudioBuffer<float> buf (2, 128);
    juce::MidiBuffer midi;
    double prev = 0, maxStep = 0, ref = 0;
    long allocs = 0;
    for (int blk = 0; blk < 400; ++blk)
    {
        if (blk == 100) p.setAuditionBand (0);
        if (blk == 250) p.setAuditionBand (-1);
        for (int i = 0; i < 128; ++i)
        {
            const float s = 0.5f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * 300.0 * (blk * 128 + i) / fs);
            buf.setSample (0, i, s);
            buf.setSample (1, i, s);
        }
        gAllocs = 0; gTrack = true;
        p.processBlock (buf, midi);
        gTrack = false; allocs += gAllocs.load();
        for (int i = 0; i < 128; ++i)
        {
            const double y = buf.getSample (0, i);
            const double step = std::abs (y - prev);
            if (blk < 90) ref = std::max (ref, step); // pendiente máxima de la sinusoide sola
            else maxStep = std::max (maxStep, step);
            prev = y;
        }
    }
    metric ("Pendiente máxima al activar/desactivar el solo / pendiente de la señal", maxStep / ref, "");
    EXPECT (maxStep <= ref * 1.05);
    metric ("Asignaciones en processBlock con el solo", (double) allocs, "");
    EXPECT (allocs == 0);
}

void testAutoGainOnSignal()
{
    // Auto gain con análisis: la sonoridad medida no cambia al añadir un realce fuerte
    const double fs = 48000.0;
    PrismQAudioProcessor p;
    p.prepareToPlay (fs, 512);
    long allocs = 0;
    p.getAnalysis().startListening();
    feed (p, pinkWithResonance (fs, 22.0, 5), {}, 512, allocs);
    EXPECT (waitForAnalysis (p, 60000));
    EXPECT (p.getProposals().waitForGeneration (10000));
    pump (100);
    const auto test = pinkWithResonance (fs, 10.0, 41);
    long a = 0;
    settle (p, 512);
    const double before = outputLufs (p, test, fs, a);
    setBand (p, 0, FilterType::Bell, 2500.0f, 6.0f, 0.8f);
    setBand (p, 1, FilterType::LowShelf, 120.0f, -4.0f, 0.7071f);
    setParam (p, params::kAutoGain, 1.0f);
    settle (p, 512);
    const double after = outputLufs (p, test, fs, a);
    metric ("Auto gain (espectro analizado): sonoridad con la curva − sin ella", after - before, "LU");
    EXPECT (std::abs (after - before) < 0.5);
}

void testBandPassInPlugin()
{
    PrismQAudioProcessor p;
    p.prepareToPlay (48000.0, 512);
    setBand (p, 0, FilterType::BandPass, 2000.0f, 0.0f, 2.0f);
    settle (p, 512);
    const double at = sineGainDb (p, 48000.0, 2000.0, 512), off = sineGainDb (p, 48000.0, 200.0, 512);
    std::printf ("    · Band Pass 2 kHz Q 2: %+.2f dB en 2 kHz, %+.1f dB en 200 Hz\n", at, off);
    EXPECT (std::abs (at) < 0.1 && off < -18.0);
}


// ============================ Fase 6: EQ dinámico ============================
void setDyn (PrismQAudioProcessor& p, int b, float thr, float range, float ratio = 4.0f, float att = 5.0f, float rel = 100.0f)
{
    setParam (p, params::bandId (b, "dyn"), 1.0f);
    setParam (p, params::bandId (b, "thr"), thr);
    setParam (p, params::bandId (b, "range"), range);
    setParam (p, params::bandId (b, "ratio"), ratio);
    setParam (p, params::bandId (b, "att"), att);
    setParam (p, params::bandId (b, "rel"), rel);
}

void testDynamicBandInPlugin()
{
    // Seno de -12 dBFS en el centro de una Bell dinámica (umbral -30, rango -8, ratio 4): exceso 18 dB → 13,5 dB,
    // limitado por el rango → -8 dB. Fuera de la banda (5 kHz) el detector apenas ve señal → sin cambio.
    PrismQAudioProcessor p;
    p.prepareToPlay (48000.0, 512);
    setBand (p, 0, FilterType::Bell, 1000.0f, 0.0f, 2.0f);
    setDyn (p, 0, -30.0f, -8.0f);
    settle (p, 512);
    const double at = sineGainDb (p, 48000.0, 1000.0, 512);
    const double away = sineGainDb (p, 48000.0, 5000.0, 512);
    // Umbral alto: el mismo seno ya no lo supera → la banda vuelve a su ganancia estática (0 dB)
    setParam (p, params::bandId (0, "thr"), 0.0f);
    settle (p, 512);
    const double quiet = sineGainDb (p, 48000.0, 1000.0, 512);
    std::printf ("    · Bell dinámica 1 kHz: %+.2f dB en 1 kHz (esperado -8), %+.2f dB en 5 kHz, %+.2f dB con umbral 0 dBFS\n", at, away, quiet);
    EXPECT (std::abs (at + 8.0) < 0.15);
    EXPECT (std::abs (away) < 0.5);
    EXPECT (std::abs (quiet) < 0.05);

    // Fase lineal (v1): solo la parte estática (documentado en LIMITATIONS)
    setParam (p, params::bandId (0, "thr"), -30.0f);
    setParam (p, params::kPhaseMode, 1.0f);
    pump (400);
    settle (p, 512);
    for (int i = 0; i < 20; ++i) processSilence (p, 10, 512);
    const double lin = sineGainDb (p, 48000.0, 1000.0, 512);
    std::printf ("    · La misma banda en fase lineal: %+.2f dB (solo parte estática)\n", lin);
    EXPECT (std::abs (lin) < 0.2);
}

void testLegacyStateClearsDynamics()
{
    // Una instancia con dinámica activada que abre una sesión antigua debe quedar con la dinámica desactivada y
    // valores por defecto (JUCE conservaría el valor actual de un parámetro que el estado no contiene).
    PrismQAudioProcessor p;
    p.prepareToPlay (48000.0, 512);
    for (int b = 0; b < 4; ++b)
        setDyn (p, b, -50.0f, 12.0f, 20.0f, 150.0f, 1500.0f);
    juce::MemoryBlock mb;
    EXPECT (juce::File (PRISM_TEST_DATA_DIR "/state_phase3.bin").loadFileAsData (mb));
    p.setStateInformation (mb.getData(), (int) mb.getSize());
    pump (50);
    int dynOn = 0;
    for (int b = 0; b < kMaxBands; ++b)
        dynOn += p.getState().getRawParameterValue (params::bandId (b, "dyn"))->load() > 0.5f ? 1 : 0;
    const float thr = p.getState().getRawParameterValue (params::bandId (0, "thr"))->load();
    const float range = p.getState().getRawParameterValue (params::bandId (1, "range"))->load();
    std::printf ("    · Sesión de la Fase 3 sobre una instancia con dinámica: %d bandas dinámicas, umbral %.1f, rango %.1f\n", dynOn, thr, range);
    EXPECT (dynOn == 0);
    EXPECT (std::abs (thr + 24.0f) < 0.01f && std::abs (range + 6.0f) < 0.01f);
}

void testDynamicStateRoundTrip()
{
    PrismQAudioProcessor a;
    a.prepareToPlay (48000.0, 512);
    setBand (a, 3, FilterType::HighShelf, 7000.0f, 2.0f, 0.7f);
    setDyn (a, 3, -27.5f, 4.5f, 2.5f, 33.0f, 420.0f);
    juce::MemoryBlock mb;
    a.getStateInformation (mb);
    PrismQAudioProcessor b;
    b.prepareToPlay (48000.0, 512);
    b.setStateInformation (mb.getData(), (int) mb.getSize());
    pump (50);
    const auto bb = readBands (b);
    EXPECT (bb[3].dynamic && std::abs (bb[3].dynThresholdDb + 27.5) < 0.05 && std::abs (bb[3].dynRangeDb - 4.5) < 0.01
            && std::abs (bb[3].dynRatio - 2.5) < 0.01 && std::abs (bb[3].dynAttackMs - 33.0) < 0.1 && std::abs (bb[3].dynReleaseMs - 420.0) < 1.0);
    // Formato de las propuestas guardadas: la banda dinámica se conserva y una estática usa el formato antiguo (7 campos)
    BandArray arr {};
    arr[2] = bb[3];
    arr[5].enabled = true; arr[5].freqHz = 300; arr[5].gainDb = -2;
    const auto str = bandsToString (arr);
    const auto back = bandsFromString (str);
    EXPECT (back[2].dynamic && std::abs (back[2].dynReleaseMs - bb[3].dynReleaseMs) < 0.01 && ! back[5].dynamic);
    EXPECT (str.fromFirstOccurrenceOf (";", false, false).containsChar (':') && juce::StringArray::fromTokens (str.fromFirstOccurrenceOf (";", false, false), ":", "").size() == 7);
    std::printf ("    · Estado y propuestas conservan la dinámica: %s\n", str.toRawUTF8());
}

// ============================ Distribución ============================
void testMonoAndStereo()
{
    // Mono → mono y estéreo → estéreo, a varias frecuencias de muestreo y tamaños de bloque
    for (int channels : { 1, 2 })
        for (double fs : { 44100.0, 96000.0 })
            for (int block : { 64, 1024 })
            {
                PrismQAudioProcessor p;
                juce::AudioProcessor::BusesLayout layout;
                const auto set = channels == 1 ? juce::AudioChannelSet::mono() : juce::AudioChannelSet::stereo();
                layout.inputBuses.add (set);
                layout.outputBuses.add (set);
                EXPECT (p.setBusesLayout (layout));
                p.prepareToPlay (fs, block);
                setBand (p, 0, FilterType::Bell, 1000.0f, 6.0f, 1.0f);
                juce::AudioBuffer<float> buf (channels, block);
                juce::MidiBuffer midi;
                double peak = 0;
                bool finite = true;
                for (int pos = 0; pos < (int) fs; pos += block)
                {
                    for (int ch = 0; ch < channels; ++ch)
                        for (int i = 0; i < block; ++i)
                            buf.setSample (ch, i, 0.25f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * 1000.0 * (pos + i) / fs));
                    p.processBlock (buf, midi);
                    if (pos > (int) fs / 2)
                        for (int ch = 0; ch < channels; ++ch)
                            for (int i = 0; i < block; ++i)
                            {
                                finite &= std::isfinite (buf.getSample (ch, i));
                                peak = std::max (peak, (double) std::abs (buf.getSample (ch, i)));
                            }
                }
                const double g = juce::Decibels::gainToDecibels (peak / 0.25);
                std::printf ("    · %s %.0f Hz bloque %4d: +6 dB @1 kHz medido %+.3f dB\n", channels == 1 ? "mono   " : "estéreo", fs, block, g);
                EXPECT (finite && std::abs (g - 6.0) < 0.05);
            }
}

void testConcurrentAutomation()
{
    // El host automatiza parámetros desde otro hilo mientras el audio procesa: sin valores no finitos,
    // sin asignaciones en el hilo de audio y con la salida acotada.
    const double fs = 48000.0;
    PrismQAudioProcessor p;
    p.prepareToPlay (fs, 256);
    setBand (p, 0, FilterType::Bell, 1000.0f, 0.0f, 1.0f);
    setBand (p, 1, FilterType::LowCut, 40.0f, 0.0f, 0.7071f, 2);
    std::atomic<bool> run { true };
    std::thread host ([&]
    {
        juce::Random rng (3);
        auto& st = p.getState();
        const char* ids[] { "b01_freq", "b01_gain", "b01_q", "b02_freq", "intensity", "out_gain", "b01_type", "b01_active", "phase_mode" };
        int k = 0;
        while (run.load())
        {
            if (auto* prm = st.getParameter (ids[k % 9])) prm->setValueNotifyingHost (rng.nextFloat());
            ++k;
            if (k % 20 == 0) std::this_thread::sleep_for (std::chrono::milliseconds (1));
        }
    });
    juce::AudioBuffer<float> buf (2, 256);
    juce::MidiBuffer midi;
    juce::Random noise (9);
    bool finite = true;
    double peak = 0;
    long allocs = 0;
    for (int blk = 0; blk < (int) (10 * fs / 256); ++blk)
    {
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < 256; ++i) buf.setSample (ch, i, 0.1f * (noise.nextFloat() * 2.0f - 1.0f));
        gAllocs = 0; gTrack = true;
        p.processBlock (buf, midi);
        gTrack = false; allocs += gAllocs.load();
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < 256; ++i)
            {
                finite &= std::isfinite (buf.getSample (ch, i));
                peak = std::max (peak, (double) std::abs (buf.getSample (ch, i)));
            }
        if (blk % 50 == 0) pump (1);
    }
    run = false;
    host.join();
    metric ("Automatización concurrente (10 s de audio): pico de salida", peak, "lin");
    metric ("Asignaciones en processBlock", (double) allocs, "");
    EXPECT (finite);
    EXPECT (allocs == 0);
    EXPECT (peak < 0.1 * std::pow (10.0, (30.0 * 1.5 + 24.0) / 20.0)); // entrada × ganancia máxima posible
}

int renderUi (const juce::File& out, const char* wavPath, int listenSlot = -1, bool simple = false, juce::String variant = {})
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
    if (variant == "dynamic")
    {
        setDyn (p, 2, -45.0f, -8.0f, 4.0f, 10.0f, 150.0f);
        setDyn (p, 5, -40.0f, 4.0f, 2.0f, 20.0f, 300.0f);
    }
    if (variant == "custom" && p.getProposals().getSet())
    {
        // Propuesta B aplicada y personalizada: una banda movida y otra bloqueada
        p.getProposals().apply (2);
        pump (100);
        const auto b = readBands (p);
        for (int i = 0; i < kMaxBands; ++i)
            if (b[(size_t) i].enabled && typeHasGain (b[(size_t) i].type))
            {
                setParam (p, params::bandId (i, "gain"), (float) b[(size_t) i].gainDb + 3.0f);
                setParam (p, params::bandId (i, "freq"), (float) b[(size_t) i].freqHz * 1.4f);
                break;
            }
        for (int i = 0; i < kMaxBands; ++i)
            if (b[(size_t) i].enabled && b[(size_t) i].type == FilterType::LowCut) { p.getProposals().setLocked (i, true); break; }
        pump (300);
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
    if (wavPath == nullptr || variant == "dynamic")
        for (auto* child : ed->getChildren())
            if (auto* graph = dynamic_cast<prism::EqGraph*> (child))
                graph->setSelectedBand (2);
    if (variant == "custom")
        for (auto* child : ed->getChildren())
            if (auto* graph = dynamic_cast<prism::EqGraph*> (child))
                for (int i = 0; i < kMaxBands; ++i)
                    if (p.getProposals().isBandModified (i)) { graph->setSelectedBand (i); break; }
    pump (200);
    const bool small = variant == "small";
    ed->setSize (small ? 1000 : 1240, small ? 680 : 800);
    pump (100);
    auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, variant == "scale2" ? 2.0f : 1.5f);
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
                         argc > 4 ? juce::String (argv[4]).getIntValue() : -1, argc > 5 && juce::String (argv[5]) == "simple",
                         argc > 5 ? juce::String (argv[5]) : juce::String());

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
        { "Phase4_LegacySessionPhase3", testLegacySession },
        { "Phase4_GraphDragUndo", testGraphDragIsOneUndoStep },
        { "Phase4_LocksAndCustomisation", testLocksAndCustomisation },
        { "Phase4_BandSolo", testAudition },
        { "Phase4_AutoGainOnSignal", testAutoGainOnSignal },
        { "Phase4_BandPass", testBandPassInPlugin },
        { "Dist_MonoAndStereo", testMonoAndStereo },
        { "Dist_ConcurrentAutomation", testConcurrentAutomation },
        { "Phase6_DynamicBandInPlugin", testDynamicBandInPlugin },
        { "Phase6_LegacyStateClearsDynamics", testLegacyStateClearsDynamics },
        { "Phase6_DynamicStateRoundTrip", testDynamicStateRoundTrip },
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
