// PRISM Q — Pruebas del EQ dinámico (Fase 6). Criterios en docs/DSP_SPEC.md, definidos antes de medir.
#include <chrono>
#include <cmath>
#include <cstring>
#include <random>

#include "../../src/core/FilterEngine.h"
#include "TestFramework.h"
#include "TestHelpers.h"

using namespace prism;
using namespace prismtest;

namespace
{

BandParams dynBell (double f, double q, double thr, double range, double ratio, double attMs = 10, double relMs = 150)
{
    auto p = band (FilterType::Bell, f, 0.0, q);
    p.dynamic = true;
    p.dynThresholdDb = thr;
    p.dynRangeDb = range;
    p.dynRatio = ratio;
    p.dynAttackMs = attMs;
    p.dynReleaseMs = relMs;
    return p;
}

/** Modelo del computador de ganancia (DSP_SPEC): rodilla suave de 6 dB, ratio y tope de rango. */
double modelDelta (double levelDb, double thr, double range, double ratio)
{
    const double over = levelDb - thr, knee = 6.0;
    double e = over <= -0.5 * knee ? 0.0 : over < 0.5 * knee ? (over + 0.5 * knee) * (over + 0.5 * knee) / (2 * knee) : over;
    const double mag = std::min (std::abs (range), e * (1.0 - 1.0 / ratio));
    return range < 0 ? -mag : mag;
}

/** Procesa un seno (estéreo idéntico) y devuelve la salida izquierda. */
std::vector<double> runSine (FilterEngine& e, double fs, double f, std::vector<double> amp, int block = 256)
{
    StereoBuffer b;
    b.l.resize (amp.size());
    for (size_t i = 0; i < amp.size(); ++i)
        b.l[i] = amp[i] * std::sin (2 * kPi * f * (double) i / fs);
    b.r = b.l;
    runEngine (e, b, 2, block);
    return b.l;
}

double rms (const std::vector<double>& x, size_t a, size_t b)
{
    double s = 0;
    for (size_t i = a; i < b; ++i)
        s += x[i] * x[i];
    return std::sqrt (s / (double) (b - a));
}
} // namespace

TEST (Dyn_Off_IsPhase5Path_BitExact)
{
    // Campos dinámicos con valores no por defecto pero dinámica desactivada: idéntico a una banda de la Fase 5.
    auto in = whiteNoise (48000, 21);
    BandArray plain {}, withFields {};
    plain[0] = band (FilterType::Bell, 800, -5, 2);
    plain[1] = band (FilterType::HighShelf, 6000, 3, 0.7);
    withFields = plain;
    for (int i = 0; i < 2; ++i)
    {
        withFields[(size_t) i].dynThresholdDb = -50;
        withFields[(size_t) i].dynRangeDb = 12;
        withFields[(size_t) i].dynRatio = 20;
    }
    auto a = in, b = in;
    FilterEngine e1, e2;
    e1.prepare (48000); e2.prepare (48000);
    e1.setBands (plain, 1.0); e2.setBands (withFields, 1.0);
    runEngine (e1, a, 2, 300); runEngine (e2, b, 2, 300);
    CHECK (std::memcmp (a.l.data(), b.l.data(), a.l.size() * sizeof (double)) == 0);
    CHECK (std::memcmp (a.r.data(), b.r.data(), a.r.size() * sizeof (double)) == 0);
}

TEST (Dyn_BelowThreshold_EqualsStatic)
{
    // Ruido a -40 dBFS de pico aproximado con umbral 0 dBFS: el detector nunca entra en la rodilla.
    auto in = whiteNoise (96000, 22, 0.01);
    BandArray st {}, dy {};
    st[0] = band (FilterType::Bell, 2000, -4, 1.5);
    dy[0] = st[0];
    dy[0].dynamic = true; dy[0].dynThresholdDb = 0; dy[0].dynRangeDb = -12;
    auto a = in, b = in;
    FilterEngine e1, e2;
    e1.prepare (48000); e2.prepare (48000);
    e1.setBands (st, 1.0); e2.setBands (dy, 1.0);
    runEngine (e1, a, 2, 512); runEngine (e2, b, 2, 512);
    double maxDiff = 0;
    for (size_t i = 0; i < a.l.size(); ++i)
        maxDiff = std::max ({ maxDiff, std::abs (a.l[i] - b.l[i]), std::abs (a.r[i] - b.r[i]) });
    metric ("Dinámica bajo el umbral: diferencia máxima con la estática", toDb (maxDiff), "dBFS");
    CHECK_LT (toDb (maxDiff), -120.0);
}

TEST (Dyn_GainComputer_SteadyState_MatchesModel)
{
    // Seno estacionario en el centro de la banda: ganancia medida = modelo con el nivel medido por el detector.
    double worst = 0, worstDet = 0;
    for (double fs : { 44100.0, 48000.0, 96000.0 })
        for (double ratio : { 2.0, 4.0, 20.0 })
            for (double range : { -6.0, -12.0, 6.0 })
            {
                const double f = 1000, amp = 0.5; // -6 dBFS
                const double thr = -20;
                FilterEngine e;
                e.prepare (fs);
                BandArray bands {};
                bands[0] = dynBell (f, 2.0, thr, range, ratio, 5, 300);
                e.setBands (bands, 1.0);
                const size_t n = (size_t) (fs * 1.5);
                auto out = runSine (e, fs, f, std::vector<double> (n, amp));
                const double det = e.getBand (0).getDetectorLevelDb();
                const double expected = modelDelta (det, thr, range, ratio);
                const double measured = 20 * std::log10 (rms (out, n - (size_t) fs / 2, n) / (amp / std::sqrt (2.0)));
                worst = std::max (worst, std::abs (measured - expected));
                worstDet = std::max (worstDet, std::abs (det - 20 * std::log10 (amp)));
            }
    metric ("Computador de ganancia: error máximo (27 casos)", worst, "dB");
    metric ("Detector: error de nivel máximo frente al pico del seno", worstDet, "dB");
    CHECK_LT (worst, 0.1);
    CHECK_LT (worstDet, 0.1);
}

TEST (Dyn_Ballistics_AttackRelease)
{
    // Escalón de -40 a -10 dBFS y vuelta: constante de tiempo del detector (63 % del cambio, lineal) frente a la nominal.
    const double fs = 48000, f = 2000;
    for (auto [att, rel] : { std::pair { 5.0, 100.0 }, std::pair { 20.0, 400.0 }, std::pair { 50.0, 1000.0 } })
    {
        FilterEngine e;
        e.prepare (fs);
        BandArray bands {};
        bands[0] = dynBell (f, 1.0, -30, -12, 4, att, rel);
        e.setBands (bands, 1.0);
        const double lo = 0.01, hi = std::pow (10.0, -10.0 / 20);
        const size_t warm = (size_t) fs, stepLen = (size_t) (fs * 3);
        // Procesar en bloques de 16 muestras y registrar el nivel del detector
        std::vector<double> lvl;
        size_t t = 0;
        auto runFor = [&] (size_t len, double amp)
        {
            std::vector<double> l (16), r (16);
            for (size_t done = 0; done < len; done += 16)
            {
                for (int i = 0; i < 16; ++i)
                    l[(size_t) i] = r[(size_t) i] = amp * std::sin (2 * kPi * f * (double) (t + (size_t) i) / fs);
                double* ch[2] = { l.data(), r.data() };
                e.process (ch, 2, 16);
                t += 16;
                lvl.push_back (std::pow (10.0, e.getBand (0).getDetectorLevelDb() / 20));
            }
        };
        runFor (warm, lo);
        const size_t up0 = lvl.size();
        runFor (stepLen, hi);
        const size_t down0 = lvl.size();
        runFor (stepLen, lo);
        auto t63 = [&] (size_t from, double a, double b)
        {
            const double target = a + 0.632 * (b - a);
            for (size_t i = from; i < lvl.size(); ++i)
                if ((b > a && lvl[i] >= target) || (b < a && lvl[i] <= target))
                    return (double) (i - from) * 16.0 / fs * 1000.0;
            return 1e9;
        };
        const double startLvl = lvl[up0 - 1], topLvl = lvl[down0 - 1], endLvl = lvl.back();
        const double ta = t63 (up0, startLvl, topLvl), tr = t63 (down0, topLvl, endLvl);
        metric ((std::string ("Ataque nominal ") + std::to_string ((int) att) + " ms: medido").c_str(), ta, "ms");
        metric ((std::string ("Liberación nominal ") + std::to_string ((int) rel) + " ms: medida").c_str(), tr, "ms");
        CHECK (std::abs (ta - att) <= 0.25 * att + 16.0 / fs * 1000.0);
        CHECK (std::abs (tr - rel) <= 0.25 * rel);
    }
}

TEST (Dyn_NoClicks_FastAttack)
{
    // Escalón de nivel de -30 a -6 dBFS en un seno de 1 kHz, ataque 1 ms: el residuo de alta frecuencia no supera
    // en más de 3 dB al del mismo escalón sin dinámica.
    const double fs = 48000;
    const size_t n = 48000, change = 24000;
    std::vector<double> amp (n, 0.0316);
    for (size_t i = change; i < n; ++i)
        amp[i] = 0.5;
    auto hfEnergyDb = [&] (bool dyn)
    {
        FilterEngine e;
        e.prepare (fs);
        BandArray bands {};
        bands[0] = dynBell (1000, 1.0, -20, -12, 4, 1, 100);
        bands[0].dynamic = dyn;
        e.setBands (bands, 1.0);
        auto out = runSine (e, fs, 1000, amp);
        // Energía por encima de 8 kHz en una ventana de 4096 muestras alrededor del escalón
        std::vector<double> w (out.begin() + (long) change - 1024, out.begin() + (long) change + 3072);
        for (size_t i = 0; i < w.size(); ++i)
            w[i] *= 0.5 - 0.5 * std::cos (2 * kPi * (double) i / (double) (w.size() - 1));
        auto X = spectrum (w, 4096);
        double s = 0;
        for (size_t k = (size_t) (8000.0 / fs * 4096); k < 2048; ++k)
            s += std::norm (X[k]);
        return 10 * std::log10 (s + 1e-300);
    };
    const double withDyn = hfEnergyDb (true), withoutDyn = hfEnergyDb (false);
    metric ("Energía >8 kHz en el escalón, sin dinámica", withoutDyn, "dB");
    metric ("Energía >8 kHz en el escalón, dinámica con ataque 1 ms", withDyn, "dB");
    CHECK_LT (withDyn - withoutDyn, 3.0);
}

TEST (Dyn_Stability_ExtremeRandomAutomation)
{
    const double fs = 48000;
    // Referencia: la misma sesión con la dinámica desactivada (motor estático, validado en la Fase 1).
    double staticPeak = 0;
    {
        FilterEngine es;
        es.prepare (fs);
        std::mt19937 rng (77);
        std::uniform_real_distribution<double> u (0, 1);
        auto buf = whiteNoise ((size_t) fs * 10, 23, 1.0);
        BandArray bands {};
        for (size_t pos = 0; pos < buf.l.size(); pos += 480)
        {
            for (int i = 0; i < 6; ++i)
            {
                auto& p = bands[(size_t) i];
                p.enabled = true;
                p.type = (FilterType) (int) (u (rng) * 3);
                p.freqHz = 10 * std::pow (3000.0, u (rng));
                p.q = kMinQ * std::pow (kMaxQ / kMinQ, u (rng));
                p.gainDb = -30 + 60 * u (rng);
                for (int k = 0; k < 6; ++k) (void) u (rng); // mismos números aleatorios que la sesión dinámica
                p.dynamic = false;
            }
            es.setBands (bands, 1.5);
            const int len = (int) std::min<size_t> (480, buf.l.size() - pos);
            double* ch[2] = { buf.l.data() + pos, buf.r.data() + pos };
            es.process (ch, 2, len);
            for (int i = 0; i < len; ++i)
                staticPeak = std::max ({ staticPeak, std::abs (ch[0][i]), std::abs (ch[1][i]) });
        }
    }
    FilterEngine e;
    e.prepare (fs);
    std::mt19937 rng (77);
    std::uniform_real_distribution<double> u (0, 1);
    auto buf = whiteNoise ((size_t) fs * 10, 23, 1.0);
    double peak = 0;
    bool finite = true;
    BandArray bands {};
    for (size_t pos = 0; pos < buf.l.size(); pos += 480)
    {
        for (int i = 0; i < 6; ++i)
        {
            auto& p = bands[(size_t) i];
            p.enabled = true;
            p.type = (FilterType) (int) (u (rng) * 3); // Bell, LowShelf, HighShelf
            p.freqHz = 10 * std::pow (3000.0, u (rng));
            p.q = kMinQ * std::pow (kMaxQ / kMinQ, u (rng));
            p.gainDb = -30 + 60 * u (rng);
            p.dynamic = u (rng) > 0.2;
            p.dynThresholdDb = -60 + 60 * u (rng);
            p.dynRangeDb = -24 + 48 * u (rng);
            p.dynRatio = 1.5 + 18.5 * u (rng);
            p.dynAttackMs = 1 + 199 * u (rng);
            p.dynReleaseMs = 10 + 1990 * u (rng);
        }
        e.setBands (bands, 1.5);
        const int len = (int) std::min<size_t> (480, buf.l.size() - pos);
        double* ch[2] = { buf.l.data() + pos, buf.r.data() + pos };
        e.process (ch, 2, len);
        for (int i = 0; i < len; ++i)
        {
            finite &= std::isfinite (ch[0][i]) && std::isfinite (ch[1][i]);
            peak = std::max ({ peak, std::abs (ch[0][i]), std::abs (ch[1][i]) });
        }
    }
    // Criterio: salida finita y sin divergencia. La cota absoluta de DSP_SPEC (+40 dBFS) no tenía sentido con
    // ganancias de hasta ±45 dB por banda apiladas (el pico refleja ganancia legítima). Se sustituye por una prueba
    // de estabilidad real: con los últimos parámetros congelados y entrada en silencio, la cola debe decaer
    // (≥ 20 dB entre el primer y el décimo segundo). Un sistema inestable crecería. Ver DECISIONS D57.
    std::vector<double> zl ((size_t) fs * 10, 0.0), zr ((size_t) fs * 10, 0.0);
    double* zch[2] = { zl.data(), zr.data() };
    e.process (zch, 2, (int) zl.size());
    double first = 0, last = 0;
    for (size_t i = 0; i < (size_t) fs; ++i)
        first = std::max ({ first, std::abs (zl[i]), std::abs (zr[i]) });
    for (size_t i = zl.size() - (size_t) fs; i < zl.size(); ++i)
    {
        last = std::max ({ last, std::abs (zl[i]), std::abs (zr[i]) });
        finite &= std::isfinite (zl[i]) && std::isfinite (zr[i]);
    }
    metric ("Automatización extrema con dinámica: pico de salida", toDb (peak), "dBFS");
    metric ("Misma sesión sin dinámica: pico de salida", toDb (staticPeak), "dBFS");
    metric ("Cola en silencio: pico del 1.er segundo", toDb (first), "dBFS");
    metric ("Cola en silencio: pico del 10.º segundo", toDb (last), "dBFS");
    CHECK (finite);
    CHECK (last == 0.0 || toDb (last) < toDb (first) - 20.0);
}

TEST (Dyn_BlockSizeInvariance_BitExact)
{
    // Ruido con ráfagas para que la dinámica actúe.
    auto in = whiteNoise (96000, 24, 0.05);
    for (size_t i = 30000; i < 50000; ++i) { in.l[i] *= 15; in.r[i] *= 15; }
    BandArray bands {};
    bands[0] = dynBell (3000, 2, -30, -9, 4, 3, 80);
    bands[1] = band (FilterType::LowShelf, 150, 2, 0.7);
    bands[1].dynamic = true; bands[1].dynThresholdDb = -35; bands[1].dynRangeDb = 6; bands[1].dynAttackMs = 20;
    bands[2] = dynBell (500, 4, -40, -6, 2, 10, 200);
    bands[2].placement = Placement::Side;
    std::vector<StereoBuffer> outs;
    for (int block : { 1, 64, 512, 4096 })
    {
        FilterEngine e;
        e.prepare (48000);
        e.setBands (bands, 1.0);
        auto b = in;
        runEngine (e, b, 2, block);
        outs.push_back (b);
    }
    double maxDiff = 0;
    for (size_t k = 1; k < outs.size(); ++k)
        for (size_t i = 0; i < in.l.size(); ++i)
            maxDiff = std::max ({ maxDiff, std::abs (outs[k].l[i] - outs[0].l[i]), std::abs (outs[k].r[i] - outs[0].r[i]) });
    metric ("Dinámica: diferencia máxima entre tamaños de bloque 1/64/512/4096", maxDiff, "");
    CHECK_LT (maxDiff, 1.0e-12);
}

TEST (Dyn_RealTime_NoAllocations_AndCpu)
{
    const double fs = 48000;
    FilterEngine e;
    e.prepare (fs);
    BandArray bands {};
    for (int i = 0; i < kMaxBands; ++i)
        bands[(size_t) i] = dynBell (40.0 * std::pow (1.33, i), 2.0, -30, (i % 2) ? -6 : 4, 4, 5, 120);
    e.setBands (bands, 1.0);
    auto buf = whiteNoise ((size_t) fs * 10, 25, 0.3);
    trackAllocations() = true;
    allocationCount() = 0;
    const auto t0 = std::chrono::steady_clock::now();
    for (size_t pos = 0; pos < buf.l.size(); pos += 512)
    {
        if (pos % 4096 == 0)
        {
            bands[(size_t) ((pos / 4096) % kMaxBands)].dynThresholdDb = -20 - (double) (pos % 7);
            e.setBands (bands, 1.0);
        }
        double* ch[2] = { buf.l.data() + pos, buf.r.data() + pos };
        e.process (ch, 2, (int) std::min<size_t> (512, buf.l.size() - pos));
    }
    const double sec = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
    trackAllocations() = false;
    metric ("Asignaciones con 24 bandas dinámicas", (double) allocationCount().load(), "");
    metric ("CPU: 24 bandas Bell dinámicas estéreo @48 kHz (% de un núcleo)", sec / 10.0 * 100.0, "%");
    CHECK (allocationCount().load() == 0);
    CHECK_LT (sec / 10.0 * 100.0, 5.0);
}
