// Pruebas de fase lineal, auto gain y rendimiento.
#include <chrono>

#include "../../src/core/AutoGain.h"
#include "../../src/core/FirDesigner.h"
#include "TestFramework.h"
#include "TestHelpers.h"

using namespace prism;
using namespace prismtest;

namespace
{
BandArray typicalCurve()
{
    BandArray b {};
    b[0] = band (FilterType::LowCut, 30, 0, 0.7071, 3);
    b[1] = band (FilterType::Bell, 100, 6, 1.0);
    b[2] = band (FilterType::Bell, 3000, -4, 2.0);
    b[3] = band (FilterType::HighShelf, 10000, 3, 0.7071);
    b[4] = band (FilterType::Bell, 450, -2.5, 4.0);
    return b;
}
} // namespace

TEST (LinearPhase_SymmetricAndAccurate)
{
    for (double fs : { 44100.0, 48000.0, 96000.0 })
    {
        CurveModel cm;
        cm.set (typicalCurve(), 1.0, fs);
        LinearPhaseSet set;
        const int L = linearPhaseLength (fs);
        designLinearPhaseSet (cm, 2, L, set);
        CHECK (set.length == L && L % 2 == 1);
        CHECK (set.latency == (L - 1) / 2);
        CHECK (! set.needsCross);

        bool symmetric = true;
        for (int n = 0; n < L / 2; ++n)
            symmetric &= set.hLL[(size_t) n] == set.hLL[(size_t) (L - 1 - n)];
        CHECK (symmetric);

        const int N = nextPowerOfTwo (L * 4);
        auto H = spectrum (set.hLL, N);
        double worstAbove60 = 0.0, worst25to60 = 0.0, worstPhase = 0.0;
        for (int k = 1; k < N / 2; ++k)
        {
            const double f = fs * k / N;
            if (f < 25.0 || f > 20000.0)
                continue;
            const double err = std::abs (toDb (std::abs (H[(size_t) k])) - toDb (cm.domains (f).left));
            (f >= 60.0 ? worstAbove60 : worst25to60) = std::max (f >= 60.0 ? worstAbove60 : worst25to60, err);
            // Fase lineal: H·e^{+jwM} debe ser real
            const auto rot = H[(size_t) k] * std::polar (1.0, 2.0 * kPi * k * set.latency / N);
            if (std::abs (rot) > 1e-6)
                worstPhase = std::max (worstPhase, std::abs (std::arg (rot.real() >= 0 ? rot : -rot)));
        }
        char label[128];
        std::snprintf (label, sizeof label, "FIR %.0f Hz (L=%d): error magnitud 60 Hz–20 kHz", fs, L);
        metric (label, worstAbove60, "dB");
        std::snprintf (label, sizeof label, "FIR %.0f Hz: error magnitud 25–60 Hz", fs);
        metric (label, worst25to60, "dB");
        std::snprintf (label, sizeof label, "FIR %.0f Hz: desviación de fase lineal", fs);
        metric (label, worstPhase, "rad");
        CHECK_LT (worstAbove60, 0.1);
        CHECK_LT (worst25to60, 1.0);
        CHECK_LT (worstPhase, 1e-6);
    }
}

TEST (LinearPhase_MidSideMatrix)
{
    const double fs = 48000.0;
    BandArray b {};
    b[0] = band (FilterType::Bell, 1000, 6.0, 1.0, 1, Placement::Mid);
    b[1] = band (FilterType::HighShelf, 8000, -6.0, 0.7071, 1, Placement::Side);
    CurveModel cm;
    cm.set (b, 1.0, fs);
    LinearPhaseSet set;
    designLinearPhaseSet (cm, 2, linearPhaseLength (fs), set);
    CHECK (set.needsCross);
    // Impulso solo en L: L+R de salida = Mid filtrado (x2), L-R = Side filtrado (x2)
    const int N = nextPowerOfTwo (set.length * 4);
    std::vector<double> sum (set.hLL.size()), diff (set.hLL.size());
    for (size_t i = 0; i < sum.size(); ++i)
    {
        sum[i] = set.hLL[i] + set.hLR[i];
        diff[i] = set.hLL[i] - set.hLR[i];
    }
    auto S = spectrum (sum, N), D = spectrum (diff, N);
    double worst = 0.0;
    for (int k = 1; k < N / 2; ++k)
    {
        const double f = fs * k / N;
        if (f < 60.0 || f > 20000.0)
            continue;
        const auto d = cm.domains (f);
        worst = std::max (worst, std::abs (toDb (std::abs (S[(size_t) k])) - toDb (d.mid)));
        worst = std::max (worst, std::abs (toDb (std::abs (D[(size_t) k])) - toDb (d.side)));
    }
    metric ("Matriz M/S fase lineal: error Mid/Side", worst, "dB");
    CHECK_LT (worst, 0.1);
}

TEST (AutoGain_Behaviour)
{
    const double fs = 48000.0;
    CurveModel flat;
    flat.set (BandArray {}, 1.0, fs);
    CHECK_NEAR (estimateAutoGainDb (flat, 2), 0.0, 1e-12);

    auto single = [&] (BandParams p)
    {
        BandArray b {};
        b[0] = p;
        CurveModel cm;
        cm.set (b, 1.0, fs);
        return estimateAutoGainDb (cm, 2);
    };
    const double boost = single (band (FilterType::Bell, 1000, 6, 0.5));
    const double cut = single (band (FilterType::Bell, 1000, -6, 0.5));
    const double air = single (band (FilterType::HighShelf, 16000, 6, 0.7071));
    const double broad = single (band (FilterType::LowShelf, 20000, 6, 0.7071)); // ≈ +6 dB en todo el rango
    metric ("Auto gain: Bell +6 dB Q0.5 @1 kHz", boost, "dB");
    metric ("Auto gain: Bell -6 dB Q0.5 @1 kHz", cut, "dB");
    metric ("Auto gain: High shelf +6 dB @16 kHz", air, "dB");
    metric ("Auto gain: +6 dB casi en todo el espectro", broad, "dB");
    CHECK (boost < -1.0 && boost > -6.0);
    CHECK (cut > 1.0 && cut < 6.0);
    CHECK_LT (std::abs (air), 1.5);
    CHECK_NEAR (broad, -6.0, 0.5);
    CHECK_NEAR (kWeightingMagnitude (1000.0), 1.0, 0.1);
}

TEST (Performance_24BandsStereo)
{
    const double fs = 48000.0;
    FilterEngine e;
    e.prepare (fs);
    BandArray bands {};
    for (int i = 0; i < kMaxBands; ++i)
        bands[(size_t) i] = band (FilterType::Bell, 30.0 * std::pow (1.32, i), (i % 2) ? 3.0 : -3.0, 1.0);
    e.setBands (bands, 1.0);
    auto buf = whiteNoise ((size_t) (fs * 20), 5);
    const auto t0 = std::chrono::steady_clock::now();
    runEngine (e, buf, 2, 256);
    const double sec = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
    const double load = sec / 20.0 * 100.0;
    metric ("CPU: 24 bandas Bell estéreo @48 kHz (% de un núcleo)", load, "%");
    CHECK_LT (load, 10.0);
}

TEST (Performance_MultipleInstances)
{
    const double fs = 48000.0;
    constexpr int kInstances = 32;
    std::vector<FilterEngine> engines (kInstances);
    BandArray bands {};
    for (int i = 0; i < 8; ++i)
        bands[(size_t) i] = band (FilterType::Bell, 60.0 * std::pow (1.8, i), 2.0, 1.0);
    for (auto& e : engines) { e.prepare (fs); e.setBands (bands, 1.0); }
    auto buf = whiteNoise ((size_t) fs * 5, 6);
    const auto t0 = std::chrono::steady_clock::now();
    for (auto& e : engines)
    {
        auto copy = buf;
        runEngine (e, copy, 2, 512);
    }
    const double sec = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
    metric ("CPU: 32 instancias x 8 bandas estéreo @48 kHz (% de un núcleo)", sec / 5.0 * 100.0, "%");
    CHECK_LT (sec / 5.0 * 100.0, 60.0);
}
