// Pruebas de la Fase 3: optimizador de ecualización y generador de propuestas A/B/C.
#include <chrono>
#include <cmath>

#include "../core/TestFramework.h"
#include "analysis/CandidateGenerator.h"
#include "analysis/EqOptimizer.h"

using namespace prism;
using namespace prism::analysis;

namespace
{
std::vector<double> logGrid (double step = 1.0 / 24.0)
{
    std::vector<double> f;
    for (double x = 20.0; x <= 20000.0; x *= std::exp2 (step)) f.push_back (x);
    return f;
}

BandParams band (FilterType t, double f, double g, double q, Placement p = Placement::Stereo)
{
    BandParams b;
    b.enabled = true;
    b.type = t;
    b.freqHz = f;
    b.gainDb = g;
    b.q = q;
    b.placement = p;
    return b;
}

/** Espectro tipo voz: pendiente rosa, banda útil 120 Hz–12 kHz, joroba en 450 Hz y pico en 1,3 kHz. */
SuggestInput vocalInput()
{
    SuggestInput in;
    in.sampleRate = 48000.0;
    in.instrument = Instrument::FemaleVocal;
    in.medianF0 = 220.0;
    for (double f : logGrid())
    {
        double l = -20.0 - 3.0 * std::log2 (f / 1000.0);
        if (f < 120.0) l -= 24.0 * std::log2 (120.0 / f);
        if (f > 12000.0) l -= 24.0 * std::log2 (f / 12000.0);
        l += 6.0 * std::exp (-std::pow (std::log2 (f / 450.0) / 0.5, 2.0));
        in.freqs.push_back (f);
        in.levelDb.push_back (l);
    }
    in.findings.push_back ({ FindingType::LowMidExcess, 0.8, 250, 800, 6.0, "" });
    const double q = 8.0, fr = 1300.0;
    in.findings.push_back ({ FindingType::Resonance, 0.7, fr / std::pow (2.0, 0.5 / q), fr * std::pow (2.0, 0.5 / q), 9.0, "" });
    return in;
}

double curveAt (const CandidateSet& s, size_t k, double fq)
{
    size_t best = 0;
    for (size_t i = 0; i < s.freqs.size(); ++i)
        if (std::abs (std::log (s.freqs[i] / fq)) < std::abs (std::log (s.freqs[best] / fq))) best = i;
    return s.candidates[k].curveDb[best];
}

double maxAbove (const std::vector<double>& f, const std::vector<double>& c, double lo, double hi)
{
    double m = -1e9;
    for (size_t i = 0; i < f.size(); ++i)
        if (f[i] >= lo && f[i] <= hi) m = std::max (m, c[i]);
    return m;
}
} // namespace

TEST (Optimizer_RecoversKnownCurve)
{
    // Objetivo construido con tres filtros conocidos: el optimizador debe reproducirlo con pocos filtros.
    FitProblem pr;
    pr.freqs = logGrid();
    pr.targetDb = responseDb ({ band (FilterType::Bell, 300, -6, 2.0), band (FilterType::Bell, 3000, 3, 1.0),
                                band (FilterType::HighShelf, 9000, 2, 0.7071) }, pr.freqs, 48000.0);
    pr.fitWeight.assign (pr.freqs.size(), 1.0);
    OptimizerSettings s;
    s.maxBands = 6;
    s.maxCutDb = 9;
    s.maxBoostDb = 4;
    FitReport rep;
    const auto t0 = std::chrono::steady_clock::now();
    const auto bands = fitBands (pr, s, &rep);
    const double ms = std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t0).count();
    prismtest::metric ("error RMS del ajuste", rep.fitRmsDb, "dB");
    prismtest::metric ("bandas usadas", (double) bands.size(), "");
    prismtest::metric ("evaluaciones de coste", rep.evaluations, "");
    prismtest::metric ("tiempo", ms, "ms");
    CHECK_LT (rep.fitRmsDb, 0.35);
    CHECK (bands.size() >= 2 && bands.size() <= 5);
    for (const auto& b : bands)
        CHECK (b.gainDb <= s.maxBoostDb + 1e-9 && b.gainDb >= -s.maxCutDb - 1e-9);
}

TEST (Optimizer_PenaltiesReduceFilters)
{
    // Con un coste por filtro alto, el mismo objetivo se resuelve con menos bandas (y peor ajuste).
    FitProblem pr;
    pr.freqs = logGrid();
    pr.targetDb = responseDb ({ band (FilterType::Bell, 200, -3, 1.5), band (FilterType::Bell, 800, 1.5, 2.0),
                                band (FilterType::Bell, 2500, -2, 3.0), band (FilterType::Bell, 7000, 1, 2.0) },
                              pr.freqs, 48000.0);
    pr.fitWeight.assign (pr.freqs.size(), 1.0);
    OptimizerSettings cheap, costly;
    cheap.lambdaBand = 0.005;
    costly.lambdaBand = 0.4;
    FitReport a, b;
    const auto many = fitBands (pr, cheap, &a);
    const auto few = fitBands (pr, costly, &b);
    prismtest::metric ("bandas con coste por filtro bajo", (double) many.size(), "");
    prismtest::metric ("bandas con coste por filtro alto", (double) few.size(), "");
    CHECK_LT ((double) few.size(), (double) many.size());
    CHECK_LT (a.fitRmsDb, b.fitRmsDb + 1e-9);
}

TEST (Candidates_VocalProblemsAndIndependence)
{
    const auto in = vocalInput();
    const auto t0 = std::chrono::steady_clock::now();
    const auto set = generateCandidates (in);
    const double ms = std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t0).count();
    CHECK (set.valid);
    prismtest::metric ("tiempo de generación de las tres propuestas", ms, "ms");
    prismtest::metric ("distancia mínima entre propuestas", set.minDistanceDb, "dB");
    CHECK_LT (ms, 2000.0);
    CHECK (set.minDistanceDb >= 0.8);

    CHECK (set.candidates[0].name == "Natural");
    CHECK (set.candidates[1].name == "Cálida");
    CHECK (set.candidates[2].name == "Aire y presencia");

    for (size_t k = 0; k < 3; ++k)
    {
        const auto& c = set.candidates[k];
        // Cada propuesta recorta la joroba de 450 Hz y la resonancia de 1,3 kHz (B y C con más decisión)
        const auto curveAt = [&] (double fq)
        {
            size_t best = 0;
            for (size_t i = 0; i < set.freqs.size(); ++i)
                if (std::abs (std::log (set.freqs[i] / fq)) < std::abs (std::log (set.freqs[best] / fq))) best = i;
            return c.curveDb[best];
        };
        prismtest::metric ((c.key + " " + c.name + ": curva en 450 Hz").c_str(), curveAt (450), "dB");
        prismtest::metric ((c.key + " " + c.name + ": curva en 1,3 kHz").c_str(), curveAt (1300), "dB");
        prismtest::metric ((c.key + " " + c.name + ": bandas").c_str(), c.numBands, "");
        prismtest::metric ((c.key + " " + c.name + ": cambio de sonoridad").c_str(), c.loudnessChangeDb, "dB");
        CHECK_LT (curveAt (450), k == 0 ? -0.5 : -2.0);
        CHECK_LT (curveAt (1300), -1.0);
        // No realza por debajo de 90 Hz en una voz (se admite la falda de una campana: ≤ 0,25 dB);
        // nunca supera el realce máximo de su papel
        CHECK_LT (maxAbove (set.freqs, c.curveDb, 20, 90), 0.25);
        CHECK_LT (maxAbove (set.freqs, c.curveDb, 20, 20000), 5.0 + 0.3);
        CHECK (! c.description.empty());
        for (int b = 0; b < c.numBands; ++b) CHECK (c.bands[(size_t) b].enabled);
        for (int b = c.numBands; b < kMaxBands; ++b) CHECK (! c.bands[(size_t) b].enabled);
        // Las puntuaciones están en rango
        for (double v : { c.scores.clarity, c.scores.naturalness, c.scores.balance, c.scores.transients })
            CHECK (v >= 0.0 && v <= 1.0);
    }
    // El papel A es el más prudente: menos filtros y más naturalidad que C
    CHECK (set.candidates[0].numBands <= set.candidates[2].numBands);
    CHECK (set.candidates[0].scores.naturalness >= set.candidates[2].scores.naturalness);
    // C ("Aire y presencia") es la más clara de las tres
    CHECK (set.candidates[2].scores.clarity >= set.candidates[1].scores.clarity);

    // Determinista: mismo análisis → mismas propuestas
    const auto again = generateCandidates (in);
    for (size_t k = 0; k < 3; ++k)
        for (size_t i = 0; i < set.freqs.size(); ++i)
            CHECK (set.candidates[k].curveDb[i] == again.candidates[k].curveDb[i]);
}

TEST (Candidates_CleanSignalNeedsLittle)
{
    // Mezcla con espectro rosa limpio y sin hallazgos: la propuesta transparente casi no actúa.
    SuggestInput in;
    in.sampleRate = 44100.0;
    in.instrument = Instrument::FullMix;
    for (double f : logGrid())
    {
        in.freqs.push_back (f);
        in.levelDb.push_back (-18.0 - 3.0 * std::log2 (f / 1000.0));
    }
    const auto set = generateCandidates (in);
    CHECK (set.valid);
    double maxA = 0;
    for (double v : set.candidates[0].curveDb) maxA = std::max (maxA, std::abs (v));
    prismtest::metric ("A Transparente: corrección máxima", maxA, "dB");
    prismtest::metric ("A Transparente: bandas", set.candidates[0].numBands, "");
    prismtest::metric ("C Energía: bandas", set.candidates[2].numBands, "");
    CHECK_LT (maxA, 0.5);
    CHECK (set.candidates[2].numBands >= 1); // la intención "Energía" sí aplica cambios
}

TEST (Candidates_LoudnessEstimate)
{
    // Señal de banda estrecha en 1 kHz: una campana de +6 dB centrada ahí sube la sonoridad 6 dB;
    // la misma campana en 8 kHz, donde no hay energía, no la cambia.
    SuggestInput in;
    in.sampleRate = 48000.0;
    for (double f : logGrid())
    {
        in.freqs.push_back (f);
        in.levelDb.push_back (std::abs (std::log2 (f / 1000.0)) < 0.02 ? -20.0 : -200.0);
    }
    BandArray bands {};
    bands[0] = band (FilterType::Bell, 1000, 6.0, 0.7);
    const double d = estimateLoudnessChangeDb (in, bands, 1.0);
    const double half = estimateLoudnessChangeDb (in, bands, 0.5);
    bands[0].freqHz = 8000.0;
    const double away = estimateLoudnessChangeDb (in, bands, 1.0);
    prismtest::metric ("campana +6 dB sobre la energía", d, "dB");
    prismtest::metric ("misma campana, intensidad 50 %", half, "dB");
    prismtest::metric ("campana +6 dB lejos de la energía", away, "dB");
    CHECK_NEAR (d, 6.0, 0.05);
    CHECK_NEAR (half, 3.0, 0.05);
    CHECK_LT (std::abs (away), 0.3);
}

TEST (Candidates_RespectLockedBands)
{
    // Voz con dureza en 2–5 kHz: sin bloqueo, las propuestas recortan ahí. Si el usuario bloquea un realce
    // en 3 kHz, las propuestas no deben contrarrestarlo con sus propias bandas.
    auto in = vocalInput();
    in.findings.push_back ({ FindingType::Harshness, 0.8, 2000, 5000, 6.0, "" });
    const auto free = generateCandidates (in);
    BandParams lockedBoost = band (FilterType::Bell, 3000, 4.0, 1.0);
    in.lockedBands = { lockedBoost };
    in.maxBands = kMaxBands - 1;
    const auto locked = generateCandidates (in);
    const auto at = [] (const CandidateSet& s, size_t k, double fq)
    {
        size_t best = 0;
        for (size_t i = 0; i < s.freqs.size(); ++i)
            if (std::abs (std::log (s.freqs[i] / fq)) < std::abs (std::log (s.freqs[best] / fq))) best = i;
        return s.candidates[k].curveDb[best];
    };
    for (size_t k = 0; k < 3; ++k)
    {
        // curveDb incluye la banda bloqueada: lo que se oye es su realce casi intacto
        std::vector<BandParams> own (locked.candidates[k].bands.begin(), locked.candidates[k].bands.begin() + locked.candidates[k].numBands);
        const auto ownDb = responseDb (own, std::vector<double> { 3000.0 }, 48000.0);
        prismtest::metric (("Propuesta " + locked.candidates[k].key + ": su corrección en 3 kHz sin bloqueo").c_str(), at (free, k, 3000), "dB");
        prismtest::metric (("Propuesta " + locked.candidates[k].key + ": su corrección en 3 kHz con realce bloqueado").c_str(), ownDb[0], "dB");
        CHECK (ownDb[0] > -1.0);                         // no anula la decisión del usuario
        CHECK_LT (std::abs (at (locked, k, 3000) - 4.0), 1.5); // lo que se oye conserva el realce
        CHECK (locked.candidates[k].numBands <= kMaxBands - 1);
    }
    // Sin bandas libres, las propuestas quedan vacías en vez de pisar las bloqueadas
    in.maxBands = 0;
    const auto none = generateCandidates (in);
    for (const auto& c : none.candidates) CHECK (c.numBands == 0);
}

TEST (Phase5_ExplanationsAreDerived)
{
    const auto set = generateCandidates (vocalInput());
    // B y C recortan la resonancia de 1,3 kHz y los medios graves: sus explicaciones deben decirlo
    for (size_t k = 1; k < 3; ++k)
    {
        std::string all;
        for (const auto& r : set.candidates[k].reasons) all += r + " | ";
        std::printf ("    · %s %s: %s\n", set.candidates[k].key.c_str(), set.candidates[k].name.c_str(), all.c_str());
        CHECK (all.find ("resonancia persistente en 1,3 kHz") != std::string::npos);
        CHECK (all.find ("medios graves") != std::string::npos);
    }
    // Una mezcla limpia: la propuesta transparente explica que no interviene
    SuggestInput clean;
    clean.instrument = Instrument::FullMix;
    for (double f : logGrid()) { clean.freqs.push_back (f); clean.levelDb.push_back (-18.0 - 3.0 * std::log2 (f / 1000.0)); }
    const auto cs = generateCandidates (clean);
    CHECK (! cs.candidates[0].reasons.empty() && cs.candidates[0].reasons[0].find ("No interviene") == 0);
}

TEST (Phase5_IntentionsAdaptToTheRecording)
{
    // La voz ya tiene +5 dB de cuerpo en 220 Hz: la intención "Cálida" (+1,5 dB en 220 Hz) no debe añadir más
    auto in = vocalInput();
    in.findings.clear();
    for (size_t i = 0; i < in.freqs.size(); ++i)
        in.levelDb[i] += 5.0 * std::exp (-std::pow (std::log2 (in.freqs[i] / 220.0) / 0.4, 2.0)) - 6.0 * std::exp (-std::pow (std::log2 (in.freqs[i] / 450.0) / 0.5, 2.0));
    const auto adaptive = generateCandidates (in);
    in.responsiveIntentions = false;
    const auto fixed = generateCandidates (in);
    const double a = curveAt (adaptive, 1, 220.0), f = curveAt (fixed, 1, 220.0);
    prismtest::metric ("B Cálida en 220 Hz con la intención fija", f, "dB");
    prismtest::metric ("B Cálida en 220 Hz adaptada (la zona ya sobresale)", a, "dB");
    CHECK_LT (a, f - 0.5);
    std::string all;
    for (const auto& r : adaptive.candidates[1].reasons) all += r + " | ";
    std::printf ("    · Explicación de B: %s\n", all.c_str());
    CHECK (all.find ("No realza") != std::string::npos || all.find ("reducida") != std::string::npos);
}

TEST (Phase5_LowConfidenceIsConservative)
{
    auto in = vocalInput();
    in.confidence = 1.0;
    const auto sure = generateCandidates (in);
    in.confidence = 0.2;
    const auto unsure = generateCandidates (in);
    CHECK (! sure.conservative && unsure.conservative);
    CHECK (unsure.candidates[2].name == "Carácter"); // intenciones genéricas, no las de "voz"
    double ms = 0, mu = 0;
    for (size_t i = 0; i < sure.freqs.size(); ++i)
    {
        ms = std::max (ms, std::abs (sure.candidates[2].curveDb[i] - sure.candidates[0].curveDb[i]));
        mu = std::max (mu, std::abs (unsure.candidates[2].curveDb[i] - unsure.candidates[0].curveDb[i]));
    }
    prismtest::metric ("Máx. diferencia C − A con confianza 1,0", ms, "dB");
    prismtest::metric ("Máx. diferencia C − A con confianza 0,2", mu, "dB");
    CHECK_LT (mu, ms);
    // Las correcciones de problemas medidos (resonancia) se mantienen: no dependen del instrumento
    CHECK_LT (curveAt (unsure, 1, 1300.0), -1.0);
}
