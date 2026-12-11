// Pruebas de la Fase 6: decisión estática/dinámica (DynamicsAdvisor) verificada procesando el mismo audio con el
// motor DSP real (FilterEngine). Criterios en docs/DSP_SPEC.md §Automatización.
#include <chrono>
#include <cmath>
#include <cstdio>
#include <random>

#include "../core/TestFramework.h"
#include "analysis/DynamicsAdvisor.h"
#include "analysis/AnalysisEngine.h"
#include "core/FilterEngine.h"

using namespace prism;
using namespace prism::analysis;
using namespace prismtest;

namespace
{
constexpr double kFs = 48000.0;

/** Ruido rosa aproximado (Voss-McCartney simplificado con filtro de un polo) + componente en una banda estrecha. */
struct Signal
{
    std::vector<float> l, r;
    std::vector<bool> burst; // true en las muestras donde suena el problema
};

Signal makeSignal (double seconds, double problemHz, bool intermittent, double problemDb, unsigned seed)
{
    std::mt19937 rng (seed);
    std::normal_distribution<double> g (0.0, 1.0);
    const size_t n = (size_t) (seconds * kFs);
    Signal s;
    s.l.resize (n); s.r.resize (n); s.burst.assign (n, false);
    // Base: ruido con pendiente ~ -3 dB/oct (pasa-bajos de un polo sobre ruido blanco más algo de blanco)
    double lp = 0;
    // Problema: ruido pasa-banda estrecho alrededor de problemHz (SVF del núcleo)
    SectionCoeffs bp;
    bp.order = 2;
    bp.g = std::tan (3.141592653589793 * problemHz / kFs);
    bp.k = 1.0 / 6.0;
    bp.m0 = 0; bp.m1 = bp.k; bp.m2 = 0;
    bp.finalise();
    SectionState st;
    const double probAmp = std::pow (10.0, problemDb / 20.0);
    for (size_t i = 0; i < n; ++i)
    {
        lp = 0.98 * lp + 0.02 * g (rng);
        double x = 0.12 * (lp * 6.0 + 0.15 * g (rng));
        const double t = (double) i / kFs;
        const bool on = ! intermittent || std::fmod (t, 1.0) < 0.15; // 150 ms de cada segundo
        const double p = processSection (bp, st, g (rng));
        if (on)
        {
            x += probAmp * p;
            s.burst[i] = true;
        }
        s.l[i] = s.r[i] = (float) x;
    }
    return s;
}

/** Atenuación media (dB) de la energía en [lo, hi] Hz entre la entrada y la salida, separada en momentos con y sin problema. */
std::pair<double, double> attenuationInOutBursts (const Signal& s, const BandParams& band, double lo, double hi)
{
    FilterEngine e;
    e.prepare (kFs);
    BandArray arr {};
    arr[0] = band;
    e.setBands (arr, 1.0);
    std::vector<double> l (s.l.begin(), s.l.end()), r (s.r.begin(), s.r.end());
    const std::vector<double> in = l;
    for (size_t pos = 0; pos < l.size(); pos += 512)
    {
        double* ch[2] = { l.data() + pos, r.data() + pos };
        e.process (ch, 2, (int) std::min<size_t> (512, l.size() - pos));
    }
    // Energía en la zona mediante el mismo pasa-banda (centro geométrico, Q para cubrir [lo, hi])
    const double fc = std::sqrt (lo * hi), q = fc / (hi - lo);
    auto zone = [&] (const std::vector<double>& x)
    {
        SectionCoeffs c;
        c.order = 2; c.g = std::tan (3.141592653589793 * fc / kFs); c.k = 1.0 / q; c.m0 = 0; c.m1 = c.k; c.m2 = 0;
        c.finalise();
        SectionState st;
        std::vector<double> y (x.size());
        for (size_t i = 0; i < x.size(); ++i) y[i] = processSection (c, st, x[i]);
        return y;
    };
    const auto zi = zone (in), zo = zone (l);
    double eiB = 0, eoB = 0, eiQ = 0, eoQ = 0;
    for (size_t i = (size_t) kFs; i < in.size(); ++i) // el primer segundo: el detector se está cargando
    {
        // Margen de 20 ms en los bordes de cada ráfaga (ataque/liberación)
        const double t = std::fmod ((double) i / kFs, 1.0);
        if (s.burst[i] && t > 0.02 && t < 0.15) { eiB += zi[i] * zi[i]; eoB += zo[i] * zo[i]; }
        else if (! s.burst[i] && t > 0.45) { eiQ += zi[i] * zi[i]; eoQ += zo[i] * zo[i]; }
    }
    return { 10.0 * std::log10 (eoB / eiB), 10.0 * std::log10 (eoQ / eiQ) };
}

BandParams cutBand (double f, double g, double q)
{
    BandParams p;
    p.enabled = true; p.type = FilterType::Bell; p.freqHz = f; p.gainDb = g; p.q = q;
    return p;
}
} // namespace

TEST (Dyn6_IntermittentSibilance_BecomesDynamic_Verified)
{
    const auto s = makeSignal (8.0, 6500.0, true, -12.0, 3);
    const auto prof = computeLevelProfile (s.l, s.r, kFs);
    CHECK (prof.valid());
    std::vector<Finding> findings { { FindingType::Sibilance, 0.8, 5000, 9000, 9.0, "sibilancia" } };
    BandArray bands {};
    bands[0] = cutBand (6500, -6.0, 2.0);
    const auto advice = adviseDynamics (bands, 1, prof, findings, {});
    CHECK (advice.size() == 1 && bands[0].dynamic && bands[0].gainDb == 0.0);
    metric ("Umbral elegido", bands[0].dynThresholdDb, "dBFS");
    metric ("Rango elegido", bands[0].dynRangeDb, "dB");
    const auto [inBurst, between] = attenuationInOutBursts (s, bands[0], 5000, 8500);
    metric ("Atenuación en la zona durante el problema", inBurst, "dB");
    metric ("Atenuación en la zona sin el problema", between, "dB");
    CHECK (inBurst <= 0.5 * bands[0].dynRangeDb); // ≥ 50 % del rango
    CHECK (between > -1.0);                      // < 1 dB cuando no aparece
    // Comparación: la misma banda estática recorta igual en ambos momentos
    const auto [sBurst, sBetween] = attenuationInOutBursts (s, cutBand (6500, -6.0, 2.0), 5000, 8500);
    metric ("Banda estática equivalente: con el problema", sBurst, "dB");
    metric ("Banda estática equivalente: sin el problema", sBetween, "dB");
    if (! advice.empty()) std::printf ("    · %s\n", advice[0].reason.c_str());
}

TEST (Dyn6_ConstantProblem_StaysStatic)
{
    const auto s = makeSignal (8.0, 6500.0, false, -12.0, 4);
    const auto prof = computeLevelProfile (s.l, s.r, kFs);
    std::vector<Finding> findings { { FindingType::Sibilance, 0.8, 5000, 9000, 9.0, "sibilancia" } };
    BandArray bands {};
    bands[0] = cutBand (6500, -6.0, 2.0);
    const auto advice = adviseDynamics (bands, 1, prof, findings, {});
    size_t k = 0;
    for (size_t i = 0; i < prof.freqs.size(); ++i)
        if (std::abs (std::log2 (prof.freqs[i] / 6500.0)) < std::abs (std::log2 (prof.freqs[k] / 6500.0))) k = i;
    metric ("Variación p90−p50 de la región (problema constante)", prof.p90[k] - prof.p50[k], "dB");
    CHECK (advice.empty() && ! bands[0].dynamic && bands[0].gainDb == -6.0);
}

TEST (Dyn6_NoFindingOrPersistentResonance_StaysStatic)
{
    const auto s = makeSignal (8.0, 6500.0, true, -12.0, 5);
    const auto prof = computeLevelProfile (s.l, s.r, kFs);
    BandArray a {};
    a[0] = cutBand (6500, -6.0, 2.0);
    CHECK (adviseDynamics (a, 1, prof, {}, {}).empty() && ! a[0].dynamic); // sin hallazgo asociado no se inventa
    Resonance res;
    res.freqHz = 6500; res.persistence = 0.9; res.severity = 1;
    BandArray b {};
    b[0] = cutBand (6500, -6.0, 6.0);
    CHECK (adviseDynamics (b, 1, prof, {}, { res }).empty() && ! b[0].dynamic); // resonancia constante → estática
    res.persistence = 0.3;
    BandArray c {};
    c[0] = cutBand (6500, -6.0, 6.0);
    CHECK (adviseDynamics (c, 1, prof, {}, { res }).size() == 1 && c[0].dynamic); // ocasional → dinámica
    // Realces y bandas de corte nunca se vuelven dinámicos
    BandArray d {};
    d[0] = cutBand (6500, +4.0, 2.0);
    d[1] = cutBand (6500, -6.0, 2.0); d[1].type = FilterType::LowCut;
    std::vector<Finding> f { { FindingType::Sibilance, 0.8, 5000, 9000, 9.0, "" } };
    CHECK (adviseDynamics (d, 2, prof, f, {}).empty());
}

TEST (Dyn6_LevelProfile_Cost)
{
    const auto s = makeSignal (20.0, 3000.0, true, -10.0, 6);
    const auto t0 = std::chrono::steady_clock::now();
    const auto prof = computeLevelProfile (s.l, s.r, kFs);
    const double sec = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
    metric ("Perfil de nivel: 20 s estéreo a 48 kHz", sec, "s");
    metric ("Perfil de nivel: bandas", (double) prof.freqs.size(), "");
    CHECK (prof.valid() && prof.freqs.size() >= 25);
    CHECK_LT (sec, 2.0);
}
