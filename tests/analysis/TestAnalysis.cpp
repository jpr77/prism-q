// Pruebas del motor de análisis con señales sintéticas de respuesta conocida.
#include <chrono>
#include <cmath>
#include <random>

#include "../core/TestFramework.h"
#include "analysis/AnalysisEngine.h"
#include "analysis/Resampler.h"
#include "core/FilterEngine.h"

using namespace prism::analysis;

namespace
{
constexpr double kPi = 3.14159265358979323846;

const VggTagger& tagger()
{
    static VggTagger t = [] { VggTagger v; PqnnFile f; auto b = readFileBytes (PRISM_MODEL_PATH); f.parse (b.data(), b.size()); v.load (f); return v; }();
    return t;
}

std::vector<float> sine (double f, double ampDbfs, double sec, double fs)
{
    std::vector<float> x ((size_t) (sec * fs));
    const double a = std::pow (10.0, ampDbfs / 20.0);
    for (size_t i = 0; i < x.size(); ++i) x[i] = (float) (a * std::sin (2 * kPi * f * (double) i / fs));
    return x;
}

std::vector<float> noise (double sec, double fs, double amp, unsigned seed, bool pink)
{
    std::mt19937 rng (seed);
    std::normal_distribution<double> n (0.0, 1.0);
    std::vector<float> x ((size_t) (sec * fs));
    double b0 = 0, b1 = 0, b2 = 0, b3 = 0, b4 = 0, b5 = 0, b6 = 0;
    for (auto& v : x)
    {
        const double w = n (rng);
        if (! pink) { v = (float) (amp * w); continue; }
        b0 = 0.99886 * b0 + w * 0.0555179; b1 = 0.99332 * b1 + w * 0.0750759; b2 = 0.96900 * b2 + w * 0.1538520;
        b3 = 0.86650 * b3 + w * 0.3104856; b4 = 0.55000 * b4 + w * 0.5329522; b5 = -0.7616 * b5 - w * 0.0168980;
        v = (float) (amp * 0.11 * (b0 + b1 + b2 + b3 + b4 + b5 + b6 + w * 0.5362));
        b6 = w * 0.115926;
    }
    return x;
}

/** Melodía de notas armónicas (cada una 250 ms) — los armónicos cambian de frecuencia todo el tiempo. */
std::vector<float> melody (double fs, double sec, unsigned seed, double baseHz = 196.0)
{
    std::mt19937 rng (seed);
    const int scale[] = { 0, 2, 4, 5, 7, 9, 11, 12, 14 };
    std::vector<float> x ((size_t) (sec * fs));
    const auto noteLen = (size_t) (0.25 * fs);
    double phase = 0;
    for (size_t start = 0; start < x.size(); start += noteLen)
    {
        const double f0 = baseHz * std::pow (2.0, scale[rng() % 9] / 12.0);
        for (size_t i = 0; i < noteLen && start + i < x.size(); ++i)
        {
            phase += 2 * kPi * f0 / fs;
            const double env = std::min (1.0, (double) i / (0.01 * fs)) * std::exp (-(double) i / (0.4 * fs));
            double v = 0;
            for (int k = 1; k * f0 < 0.45 * fs && k <= 30; ++k) v += std::sin (k * phase) / k;
            x[start + i] = (float) (0.2 * env * v);
        }
    }
    return x;
}

void applyBell (std::vector<float>& x, double fs, double f, double gainDb, double q)
{
    prism::FilterEngine e;
    e.prepare (fs);
    prism::BandArray b {};
    b[0].enabled = true; b[0].type = prism::FilterType::Bell; b[0].freqHz = f; b[0].gainDb = gainDb; b[0].q = q;
    e.setBands (b, 1.0);
    std::vector<double> d (x.begin(), x.end());
    double* ch[1] = { d.data() };
    // pre-roll para completar el fundido de activación de la banda
    std::vector<double> pre ((size_t) (0.05 * fs), 0.0);
    double* pch[1] = { pre.data() };
    e.process (pch, 1, (int) pre.size());
    e.process (ch, 1, (int) d.size());
    for (size_t i = 0; i < x.size(); ++i) x[i] = (float) d[i];
}

/** Sonidos de batería sintéticos. */
std::vector<float> drumLoop (double fs, double sec, bool kick, bool snare, bool hat, unsigned seed)
{
    std::mt19937 rng (seed);
    std::normal_distribution<double> n (0.0, 1.0);
    std::vector<float> x ((size_t) (sec * fs));
    const double beat = 0.25; // corcheas a 120 BPM
    for (int step = 0; step * beat < sec; ++step)
    {
        const auto s0 = (size_t) (step * beat * fs);
        for (size_t i = 0; s0 + i < x.size() && i < (size_t) (0.4 * fs); ++i)
        {
            const double t = (double) i / fs;
            double v = 0;
            if (kick && step % 4 == 0)
                v += 0.9 * std::sin (2 * kPi * (50 * t + 60 * (1 - std::exp (-t * 30)) / 30)) * std::exp (-t * 9);
            if (snare && step % 4 == 2)
            {
                // ruido de bordonera con caída espectral (paso bajo de un polo ≈ 4 kHz)
                static double lp = 0;
                lp += (n (rng) - lp) * 0.45;
                v += (0.5 * std::sin (2 * kPi * 190 * t) * std::exp (-t * 22) + 0.5 * lp * std::exp (-t * 16));
            }
            if (hat)
            {
                const double h = n (rng);
                v += 0.25 * h * std::exp (-t * 60);
            }
            x[s0 + i] += (float) v;
        }
    }
    if (hat)
    {
        // el hi-hat solo debe tener agudos: filtro pasa-altos de 6 kHz en un loop exclusivo de hi-hat
        if (! kick && ! snare)
        {
            prism::FilterEngine e;
            e.prepare (fs);
            prism::BandArray b {};
            b[0].enabled = true; b[0].type = prism::FilterType::LowCut; b[0].freqHz = 6000; b[0].q = 0.7071; b[0].slope = 5;
            e.setBands (b, 1.0);
            std::vector<double> d (x.begin(), x.end()), pre ((size_t) (0.05 * fs), 0.0);
            double* p[1] = { pre.data() }; e.process (p, 1, (int) pre.size());
            double* ch[1] = { d.data() }; e.process (ch, 1, (int) d.size());
            for (size_t i = 0; i < x.size(); ++i) x[i] = (float) d[i];
        }
    }
    return x;
}
} // namespace

// ---------------------------------------------------------------- Sonoridad (EBU Tech 3341 / 3342)
TEST (Loudness_EbuCompliance)
{
    double worst = 0;
    for (double fs : { 44100.0, 48000.0, 96000.0 })
    {
        // Test 1 y 2 de EBU 3341: seno de 1 kHz estéreo a -23 / -33 dBFS → -23 / -33 LUFS
        for (double lvl : { -23.0, -33.0 })
        {
            auto s = sine (1000, lvl, 20, fs);
            const auto r = measureLoudness (s, s, fs);
            worst = std::max (worst, std::abs (r.integratedLufs - lvl));
        }
        // Test 3: -36 / -23 / -36 dBFS durante 10 / 60 / 10 s → -23 LUFS (verifica la compuerta relativa)
        auto a = sine (1000, -36, 10, fs), b = sine (1000, -23, 60, fs);
        std::vector<float> x = a;
        x.insert (x.end(), b.begin(), b.end());
        x.insert (x.end(), a.begin(), a.end());
        worst = std::max (worst, std::abs (measureLoudness (x, x, fs).integratedLufs + 23.0));
    }
    prismtest::metric ("BS.1770 integrada: error máx. en pruebas EBU 3341 (1–3)", worst, "LU");
    CHECK_LT (worst, 0.1);

    // EBU 3342, prueba 1: -20 / -30 dBFS, 20 s cada uno → LRA = 10 ± 1 LU
    const double fs = 48000;
    auto a = sine (1000, -20, 20, fs), b = sine (1000, -30, 20, fs);
    a.insert (a.end(), b.begin(), b.end());
    const double lra = measureLoudness (a, a, fs).loudnessRange;
    prismtest::metric ("LRA, prueba 1 de EBU 3342 (esperado 10 LU)", lra, "LU");
    CHECK_NEAR (lra, 10.0, 1.0);
}

// ---------------------------------------------------------------- Remuestreo
TEST (Resampler_Quality)
{
    const double fs = 48000;
    auto x = sine (1000, -6, 2, fs);
    auto y = resample (x, fs, 16000);
    double err = 0, peak = 0;
    for (size_t i = 2000; i + 2000 < y.size(); ++i)
    {
        const double ref = std::pow (10.0, -6 / 20.0) * std::sin (2 * kPi * 1000 * (double) i / 16000);
        err = std::max (err, std::abs (y[i] - ref));
        peak = std::max (peak, (double) std::abs (y[i]));
    }
    auto alias = resample (sine (11000, -6, 2, fs), fs, 16000); // por encima de Nyquist de salida
    double aliasPeak = 0;
    for (size_t i = 2000; i + 2000 < alias.size(); ++i) aliasPeak = std::max (aliasPeak, (double) std::abs (alias[i]));
    prismtest::metric ("Remuestreo 48→16 kHz: error en seno de 1 kHz", 20 * std::log10 (err / 0.5), "dB rel.");
    prismtest::metric ("Remuestreo 48→16 kHz: rechazo de 11 kHz (aliasing)", 20 * std::log10 (aliasPeak / 0.5 + 1e-12), "dB");
    CHECK_LT (20 * std::log10 (err / 0.5), -80.0);
    CHECK_LT (20 * std::log10 (aliasPeak / 0.5 + 1e-12), -80.0);
}

// ---------------------------------------------------------------- Pitch
TEST (Pitch_YinAccuracy)
{
    double worst = 0;
    for (double f0 : { 55.0, 110.0, 220.0, 440.0, 880.0 })
    {
        std::vector<float> x ((size_t) 32000);
        for (size_t i = 0; i < x.size(); ++i)
        {
            double v = 0;
            for (int k = 1; k <= 8 && k * f0 < 7500; ++k) v += std::sin (2 * kPi * k * f0 * (double) i / 16000) / k;
            x[i] = (float) (0.3 * v);
        }
        const auto p = trackPitch (x);
        worst = std::max (worst, std::abs (p.medianF0 / f0 - 1.0));
        CHECK (p.voicedRatio > 0.9);
    }
    prismtest::metric ("YIN: error relativo máx. de f0 (55–880 Hz)", worst * 100, "%");
    CHECK_LT (worst, 0.01);
    auto n = noise (2, 16000, 0.2, 3, false);
    const auto pn = trackPitch (n);
    prismtest::metric ("YIN: fracción con pitch en ruido blanco", pn.voicedRatio, "");
    CHECK_LT (pn.voicedRatio, 0.2);
}

// ---------------------------------------------------------------- Espectro y descriptores
TEST (Spectrum_TiltAndZones)
{
    const double fs = 48000;
    auto white = noise (8, fs, 0.1, 1, false);
    auto pink = noise (8, fs, 0.1, 2, true);
    const auto sw = analyzeSpectrum (white, {}, fs);
    const auto spk = analyzeSpectrum (pink, {}, fs);
    prismtest::metric ("Inclinación ruido blanco (esperado +3 dB/oct en bandas de 1/24 oct)", sw.tiltDbPerOct, "dB/oct");
    prismtest::metric ("Inclinación ruido rosa (esperado 0 dB/oct)", spk.tiltDbPerOct, "dB/oct");
    CHECK_NEAR (sw.tiltDbPerOct, 3.0, 0.3);
    CHECK_NEAR (spk.tiltDbPerOct, 0.0, 0.4);
    // Realce conocido en graves → desviación positiva en la zona correcta y en ninguna otra
    auto boosted = pink;
    applyBell (boosted, fs, 140, 8.0, 0.7);
    const auto sb = analyzeSpectrum (boosted, {}, fs);
    prismtest::metric ("Ruido rosa + Bell +8 dB @140 Hz: desviación 60–250 Hz", sb.devBass, "dB");
    prismtest::metric ("… desviación 2–5 kHz (no debe cambiar)", sb.devPresence, "dB");
    CHECK (sb.devBass > 3.0);
    CHECK_LT (std::abs (sb.devPresence), 1.5);
    auto harsh = pink;
    applyBell (harsh, fs, 3500, 6.0, 1.0);
    const auto sh = analyzeSpectrum (harsh, {}, fs);
    prismtest::metric ("Ruido rosa + Bell +6 dB @3.5 kHz: desviación 2–5 kHz", sh.devPresence, "dB");
    prismtest::metric ("… desviación 60–250 Hz (no debe cambiar)", sh.devBass, "dB");
    CHECK (sh.devPresence > 2.5);
    CHECK_LT (std::abs (sh.devBass), 1.5);
    // Seno de 1 kHz a -12 dBFS: el espectro de largo plazo debe marcar -12 dB en 1 kHz
    const auto ss = analyzeSpectrum (sine (1000, -12, 4, fs), {}, fs);
    // La energía de un seno se reparte entre puntos vecinos de la malla: se suma ±1/12 oct
    double p1k = 0;
    for (size_t g = 0; g < ss.grid.freqs.size(); ++g)
        if (std::abs (std::log2 (ss.grid.freqs[g] / 1000.0)) < 1.0 / 12.0) p1k += std::pow (10.0, ss.meanDb[g] / 10.0);
    const double at1k = 10.0 * std::log10 (p1k);
    prismtest::metric ("Seno -12 dBFS: energía medida alrededor de 1 kHz", at1k, "dB");
    CHECK_NEAR (at1k, -12.0, 0.5);
}

TEST (Transients_PercussiveVsTonal)
{
    const double fs = 48000;
    auto drums = drumLoop (fs, 8, true, true, true, 4);
    auto tone = melody (fs, 8, 5);
    const auto sd = analyzeSpectrum (drums, {}, fs);
    const auto st = analyzeSpectrum (tone, {}, fs);
    prismtest::metric ("Percusividad (HPSS): loop de batería", sd.percussiveRatio, "");
    prismtest::metric ("Percusividad (HPSS): melodía armónica", st.percussiveRatio, "");
    prismtest::metric ("Energía transitoria: loop de batería", sd.transientEnergy, "");
    prismtest::metric ("Energía transitoria: melodía (notas de 250 ms)", st.transientEnergy, "");
    prismtest::metric ("Ataques por segundo: loop (esperado 4)", sd.onsetRate, "/s");
    prismtest::metric ("Ataques por segundo: melodía (esperado 4)", st.onsetRate, "/s");
    // Las medidas deben separar claramente ambos materiales
    CHECK (sd.percussiveRatio > 4.0 * st.percussiveRatio);
    CHECK (sd.transientEnergy > st.transientEnergy + 0.2);
    CHECK_NEAR (st.onsetRate, 4.0, 0.6);
    CHECK_NEAR (sd.onsetRate, 4.0, 0.6);
}

TEST (Stereo_CorrelationAndWidth)
{
    const double fs = 48000;
    auto n = noise (4, fs, 0.1, 6, true);
    std::vector<float> inv (n.size());
    for (size_t i = 0; i < n.size(); ++i) inv[i] = -n[i];
    auto n2 = noise (4, fs, 0.1, 7, true);
    const auto same = analyzeSpectrum (n, n, fs);
    const auto opp = analyzeSpectrum (n, inv, fs);
    const auto indep = analyzeSpectrum (n, n2, fs);
    CHECK_NEAR (same.correlation, 1.0, 1e-6);
    CHECK_NEAR (same.widthRatio, 0.0, 1e-6);
    CHECK_NEAR (opp.correlation, -1.0, 1e-6);
    CHECK_NEAR (indep.correlation, 0.0, 0.05);
    CHECK_NEAR (indep.widthRatio, 1.0, 0.1);
}

// ---------------------------------------------------------------- Resonancias vs. armónicos
TEST (Resonance_DetectsFixedPeakNotHarmonics)
{
    const double fs = 48000;
    // 1) Melodía + resonancia fija de +12 dB, Q 15 en 1.3 kHz
    auto x = melody (fs, 12, 11);
    auto bg = noise (12, fs, 0.01, 12, true);
    for (size_t i = 0; i < x.size(); ++i) x[i] += bg[i];
    applyBell (x, fs, 1300, 12.0, 15.0);
    auto x16 = resample (x, fs, 16000);
    auto rep = detectResonances (x, fs, trackPitch (x16));
    bool found = false;
    for (auto& r : rep.resonances)
    {
        std::printf ("    · resonancia detectada: %.0f Hz, +%.1f dB, Q %.1f, persistencia %.2f\n", r.freqHz, r.prominenceDb, r.q, r.persistence);
        if (std::abs (std::log2 (r.freqHz / 1300.0)) < 1.0 / 24.0) found = true;
    }
    CHECK (found);
    CHECK (rep.resonances.size() <= 2);

    // 2) Misma melodía sin resonancia → ninguna resonancia
    auto clean = melody (fs, 12, 11);
    for (size_t i = 0; i < clean.size(); ++i) clean[i] += bg[i];
    auto repClean = detectResonances (clean, fs, trackPitch (resample (clean, fs, 16000)));
    prismtest::metric ("Melodía limpia: resonancias reportadas (esperado 0)", (double) repClean.resonances.size(), "");
    CHECK (repClean.resonances.empty());

    // 3) Una sola nota sostenida (armónicos fijos todo el tiempo) → armónicos, no resonancias
    std::vector<float> held ((size_t) (10 * fs));
    for (size_t i = 0; i < held.size(); ++i)
    {
        double v = 0;
        for (int k = 1; k <= 20; ++k) v += std::sin (2 * kPi * k * 233.0 * (double) i / fs) / k;
        held[i] = (float) (0.2 * v) + bg[i % bg.size()];
    }
    auto repHeld = detectResonances (held, fs, trackPitch (resample (held, fs, 16000)));
    prismtest::metric ("Nota sostenida: resonancias reportadas (esperado 0)", (double) repHeld.resonances.size(), "");
    prismtest::metric ("Nota sostenida: picos identificados como armónicos", (double) repHeld.harmonicPeaks.size(), "");
    CHECK (repHeld.resonances.empty());
    CHECK (repHeld.harmonicPeaks.size() >= 5);
}

// ---------------------------------------------------------------- Clasificación (señales sintéticas)
TEST (Classifier_SyntheticSources)
{
    const double fs = 48000;
    struct Case { const char* name; std::vector<float> x; Instrument expected; };
    std::vector<Case> cases;
    cases.push_back ({ "bombo", drumLoop (fs, 8, true, false, false, 1), Instrument::Kick });
    cases.push_back ({ "hi-hat", drumLoop (fs, 8, false, false, true, 2), Instrument::HiHat });
    cases.push_back ({ "caja", drumLoop (fs, 8, false, true, false, 3), Instrument::Snare });
    {
        // 808: seno grave con caída larga, una nota cada segundo
        std::vector<float> x ((size_t) (8 * fs));
        const double notes[] = { 41.2, 43.65, 36.7, 49.0 };
        for (int n = 0; n < 8; ++n)
            for (size_t i = 0; i < (size_t) fs; ++i)
            {
                const double t = (double) i / fs;
                x[(size_t) n * (size_t) fs + i] = (float) (0.8 * std::sin (2 * kPi * notes[n % 4] * t) * std::exp (-t * 1.2) * std::min (1.0, t / 0.003));
            }
        cases.push_back ({ "808", std::move (x), Instrument::SubBass808 });
    }
    {
        // Bajo: diente de sierra filtrado, línea de corcheas entre 55 y 110 Hz
        std::vector<float> x ((size_t) (8 * fs));
        const double notes[] = { 55.0, 65.4, 73.4, 82.4, 98.0, 110.0, 73.4, 61.7 };
        double ph = 0;
        for (size_t i = 0; i < x.size(); ++i)
        {
            const double f = notes[(i / (size_t) (0.25 * fs)) % 8];
            ph += f / fs;
            const double tIn = (double) (i % (size_t) (0.25 * fs)) / fs;
            double v = 0;
            for (int k = 1; k <= 12; ++k) v += std::sin (2 * kPi * k * ph) / k * std::exp (-k * 0.25);
            x[i] = (float) (0.4 * v * std::exp (-tIn * 2.0));
        }
        cases.push_back ({ "bajo", std::move (x), Instrument::ElectricBass });
    }
    int ok = 0;
    for (auto& c : cases)
    {
        const auto r = analyze (c.x, {}, fs, tagger());
        CHECK (r.valid);
        const auto& cl = r.classification;
        std::printf ("    · %-7s → %-18s (confianza %.2f)  percusividad %.2f, <150 Hz %.2f, >5 kHz %.2f, f0 %.0f Hz\n",
                     c.name, instrumentName (cl.best), cl.confidence, r.spectrum.percussiveRatio, r.spectrum.lowEnergyRatio,
                     r.spectrum.highEnergyRatio, r.pitch.medianF0);
        ok += cl.best == c.expected ? 1 : 0;
        CHECK (cl.best == c.expected);
    }
    prismtest::metric ("Fuentes sintéticas clasificadas correctamente", ok, (std::string ("de ") + std::to_string (cases.size())).c_str());
}

TEST (Analysis_PerformanceAndNoAudioThreadUse)
{
    const double fs = 48000;
    auto l = melody (fs, 20, 21);
    auto r = melody (fs, 20, 22);
    const auto t0 = std::chrono::steady_clock::now();
    const auto res = analyze (l, r, fs, tagger());
    const double sec = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
    prismtest::metric ("Tiempo de análisis completo de 20 s estéreo a 48 kHz", sec, "s");
    prismtest::metric ("Parches de 3 s evaluados por la red", res.taggerPatches, "");
    CHECK (res.valid);
    CHECK_LT (sec, 20.0);
}


TEST (Phase5_NoFalseNoiseWithDigitalSilence)
{
    // Pausas en silencio digital (pista editada o con puerta): no hay ruido que medir
    const double fs = 48000;
    auto x = melody (fs, 12, 5);
    for (size_t i = 0; i < x.size(); ++i)
        if (std::fmod ((double) i / fs, 3.0) > 2.2) x[i] = 0.0f;
    const auto r = analyze (x, {}, fs, tagger());
    CHECK (r.valid);
    prismtest::metric ("Ruido de fondo medido con pausas en silencio digital", r.spectrum.noiseFloorDbfs, "dBFS");
    CHECK (r.spectrum.noiseFloorDbfs <= -140.0);
    for (const auto& f : r.findings) CHECK (f.type != FindingType::Noise);
    // Con ruido real en las pausas sí se mide
    auto y = x;
    auto bg = noise (12, fs, 0.0003, 6, true); // por debajo de la compuerta de actividad: es ruido de pausa
    for (size_t i = 0; i < y.size(); ++i) y[i] += bg[i];
    const auto r2 = analyze (y, {}, fs, tagger());
    prismtest::metric ("Ruido de fondo medido con ruido rosa en las pausas", r2.spectrum.noiseFloorDbfs, "dBFS");
    CHECK (r2.spectrum.noiseFloorDbfs > -95.0 && r2.spectrum.noiseFloorDbfs < -60.0);
}

TEST (Phase5_NasalOnlyWhereItIsAProblem)
{
    // El mismo espectro con exceso en 0,8–2 kHz: es "nasal" en una voz, pero timbre propio en una trompeta
    AnalysisResult r;
    r.sampleRate = 48000;
    r.durationSec = 10;
    r.spectrum.activeSeconds = 10;
    r.spectrum.devMid = 8.0;
    auto has = [&] (Instrument i)
    {
        for (const auto& f : detectFindings (r, i)) if (f.type == FindingType::Nasal) return true;
        return false;
    };
    CHECK (has (Instrument::FemaleVocal));
    CHECK (has (Instrument::Piano));
    CHECK (! has (Instrument::Winds));
    CHECK (! has (Instrument::Strings));
    CHECK (! has (Instrument::ElectricGuitar));
}
