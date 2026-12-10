// Pruebas del motor IIR: exactitud, identidad, estabilidad, transiciones, distorsión, tiempo real.
#include <array>
#include <cstring>

#include "../../src/core/CurveModel.h"
#include "TestFramework.h"
#include "TestHelpers.h"

using namespace prism;
using namespace prismtest;

namespace
{
// ---------- Implementación independiente: biquads del "Audio EQ Cookbook" (R. Bristow-Johnson) ----------
std::complex<double> rbjResponse (FilterType t, double f0, double gainDb, double Q, double fs, double f)
{
    const double A = std::pow (10.0, gainDb / 40.0);
    const double w0 = 2.0 * kPi * f0 / fs;
    const double c = std::cos (w0), alpha = std::sin (w0) / (2.0 * Q), sA = std::sqrt (A);
    double b0 = 1, b1 = 0, b2 = 0, a0 = 1, a1 = 0, a2 = 0;
    switch (t)
    {
        case FilterType::Bell:
            b0 = 1 + alpha * A; b1 = -2 * c; b2 = 1 - alpha * A;
            a0 = 1 + alpha / A; a1 = -2 * c; a2 = 1 - alpha / A; break;
        case FilterType::LowShelf:
            b0 = A * ((A + 1) - (A - 1) * c + 2 * sA * alpha); b1 = 2 * A * ((A - 1) - (A + 1) * c);
            b2 = A * ((A + 1) - (A - 1) * c - 2 * sA * alpha); a0 = (A + 1) + (A - 1) * c + 2 * sA * alpha;
            a1 = -2 * ((A - 1) + (A + 1) * c); a2 = (A + 1) + (A - 1) * c - 2 * sA * alpha; break;
        case FilterType::HighShelf:
            b0 = A * ((A + 1) + (A - 1) * c + 2 * sA * alpha); b1 = -2 * A * ((A - 1) + (A + 1) * c);
            b2 = A * ((A + 1) + (A - 1) * c - 2 * sA * alpha); a0 = (A + 1) - (A - 1) * c + 2 * sA * alpha;
            a1 = 2 * ((A - 1) - (A + 1) * c); a2 = (A + 1) - (A - 1) * c - 2 * sA * alpha; break;
        case FilterType::HighCut:
            b0 = (1 - c) / 2; b1 = 1 - c; b2 = (1 - c) / 2; a0 = 1 + alpha; a1 = -2 * c; a2 = 1 - alpha; break;
        case FilterType::LowCut:
            b0 = (1 + c) / 2; b1 = -(1 + c); b2 = (1 + c) / 2; a0 = 1 + alpha; a1 = -2 * c; a2 = 1 - alpha; break;
        case FilterType::Notch:
            b0 = 1; b1 = -2 * c; b2 = 1; a0 = 1 + alpha; a1 = -2 * c; a2 = 1 - alpha; break;
        case FilterType::BandPass:
            b0 = alpha; b1 = 0; b2 = -alpha; a0 = 1 + alpha; a1 = -2 * c; a2 = 1 - alpha; break;
        default: break;
    }
    const std::complex<double> z1 = std::polar (1.0, -2.0 * kPi * f / fs);
    return (b0 + b1 * z1 + b2 * z1 * z1) / (a0 + a1 * z1 + a2 * z1 * z1);
}

double designMagDb (const BandParams& p, double fs, double f)
{
    BandDesign d;
    designBand (p, 1.0, fs, d);
    return toDb (std::abs (d.response (2.0 * kPi * f / fs)));
}

/** Respuesta medida: impulso a través del motor completo (tras el fade-in). */
std::vector<std::complex<double>> measuredResponse (const BandArray& bands, double fs, int fftSize)
{
    FilterEngine e;
    e.prepare (fs);
    e.setBands (bands, 1.0);
    StereoBuffer pre ((size_t) (0.05 * fs)); // completa el fade-in con silencio
    runEngine (e, pre, 1, 256);
    StereoBuffer ir ((size_t) fftSize);
    ir.l[0] = 1.0;
    runEngine (e, ir, 1, 512);
    return spectrum (ir.l, fftSize);
}

const std::array<double, 6> kRates { 44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0 };
} // namespace

TEST (Design_MatchesIndependentCookbookBiquads)
{
    // Dos derivaciones distintas (SVF analítico vs. biquad RBJ en z) deben coincidir.
    double worst = 0.0;
    const FilterType types[] { FilterType::Bell, FilterType::LowShelf, FilterType::HighShelf,
                               FilterType::LowCut, FilterType::HighCut, FilterType::Notch, FilterType::BandPass };
    for (double fs : kRates)
        for (auto t : types)
            for (double f0 : { 40.0, 250.0, 1000.0, 5000.0, 15000.0 })
                for (double g : { -18.0, -3.0, 6.0, 15.0 })
                    for (double q : { 0.3, 0.7071, 2.0, 8.0 })
                    {
                        auto p = band (t, f0, g, q, 1);
                        BandDesign d;
                        designBand (p, 1.0, fs, d);
                        for (double f = 20.0; f < 0.49 * fs; f *= 1.07)
                        {
                            const double a = toDb (std::abs (d.response (2 * kPi * f / fs)));
                            const double b = toDb (std::abs (rbjResponse (t, f0, typeHasGain (t) ? g : 0.0, q, fs, f)));
                            if (a > -120.0)
                                worst = std::max (worst, std::abs (a - b));
                        }
                    }
    metric ("Máx. diferencia SVF vs. RBJ (todas las combinaciones)", worst, "dB");
    CHECK_LT (worst, 1.0e-6);
}

TEST (Design_KeyPointsExact)
{
    const double fs = 48000.0;
    // Bell: ganancia exacta en fc
    for (double g : { -24.0, -6.0, 3.0, 12.0, 24.0 })
        CHECK_NEAR (designMagDb (band (FilterType::Bell, 1000, g, 1.0), fs, 1000.0), g, 1e-9);
    // Shelves: asíntotas
    CHECK_NEAR (designMagDb (band (FilterType::LowShelf, 500, 9.0, 0.7071), fs, 10.0), 9.0, 0.01);
    CHECK_NEAR (designMagDb (band (FilterType::LowShelf, 500, 9.0, 0.7071), fs, 20000.0), 0.0, 0.01);
    CHECK_NEAR (designMagDb (band (FilterType::HighShelf, 2000, -7.0, 0.7071), fs, 23000.0), -7.0, 0.05);
    CHECK_NEAR (designMagDb (band (FilterType::HighShelf, 2000, -7.0, 0.7071), fs, 20.0), 0.0, 0.01);
    // Shelf: mitad de la ganancia (en dB) en la frecuencia de esquina
    CHECK_NEAR (designMagDb (band (FilterType::LowShelf, 500, 12.0, 0.7071), fs, 500.0), 6.0, 1e-9);
    // Cortes Butterworth: -3.01 dB en fc para todas las pendientes
    for (int s = 0; s < kSlopeCount; ++s)
    {
        CHECK_NEAR (designMagDb (band (FilterType::LowCut, 1000, 0, 0.7071067811865476, s), fs, 1000.0), -3.0103, 1e-3);
        CHECK_NEAR (designMagDb (band (FilterType::HighCut, 1000, 0, 0.7071067811865476, s), fs, 1000.0), -3.0103, 1e-3);
    }
    // Pendiente: orden n a 4·fc ≈ 10·log10(1 + 4^(2n)) (fs alta para minimizar el warping)
    for (int s = 0; s < kSlopeCount; ++s)
    {
        const int n = slopeToOrder (s);
        const double expected = -10.0 * std::log10 (1.0 + std::pow (4.0, 2.0 * n));
        const double got = designMagDb (band (FilterType::HighCut, 500, 0, 0.7071067811865476, s), 192000.0, 2000.0);
        CHECK_NEAR (got, expected, 0.05 * n);
    }
    // Notch: cero profundo en fc
    CHECK_LT (designMagDb (band (FilterType::Notch, 3000, 0, 4.0), fs, 3000.0), -200.0);
    // Band pass: 0 dB exactos en fc, nunca por encima, −3 dB en los extremos del ancho de banda (Q)
    for (double q : { 0.5, 2.0, 10.0 })
    {
        CHECK_NEAR (designMagDb (band (FilterType::BandPass, 2000, 0, q), fs, 2000.0), 0.0, 1e-9);
        double maxDb = -1e9;
        for (double f = 20.0; f < 23000.0; f *= 1.01)
            maxDb = std::max (maxDb, designMagDb (band (FilterType::BandPass, 2000, 0, q), fs, f));
        CHECK_LT (maxDb, 1e-9);
    }
}

TEST (Stability_ExtremeSettings_AllTypes)
{
    // Frecuencias en los límites, Q extremas y ganancias máximas, a todas las frecuencias de muestreo
    double worstPeak = 0.0;
    bool finite = true;
    int cases = 0;
    for (double fs : kRates)
        for (int t = 0; t < (int) FilterType::Count; ++t)
            for (double f0 : { kMinFreq, 20.0, 0.45 * fs, kMaxFreq })
                for (double q : { kMinQ, 0.7071, kMaxQ })
                    for (double g : { -kMaxGainDb, kMaxGainDb })
                    {
                        BandArray bands {};
                        bands[0] = band ((FilterType) t, f0, g, q, kSlopeCount - 1);
                        CurveModel m;
                        m.set (bands, 1.5, fs);
                        double maxMag = 0.0;
                        for (double f = 5.0; f < 0.5 * fs; f *= 1.02) maxMag = std::max (maxMag, m.totalMagnitude (f));
                        for (double d = 1e-2; d > 1e-7; d *= 0.8) // la región junto a Nyquist (bandas ajustadas allí)
                            maxMag = std::max (maxMag, m.totalMagnitude (0.5 * fs * (1.0 - d)));
                        FilterEngine e;
                        e.prepare (fs);
                        e.setBands (bands, 1.5);
                        StereoBuffer buf (4096);
                        std::mt19937 rng (7);
                        std::uniform_real_distribution<double> u (-0.5, 0.5);
                        double peak = 0.0;
                        for (int blk = 0; blk < 12; ++blk)
                        {
                            for (size_t i = 0; i < 4096; ++i) { buf.l[i] = u (rng); buf.r[i] = u (rng); }
                            double* ch[2] = { buf.l.data(), buf.r.data() };
                            e.process (ch, 2, 4096);
                            for (size_t i = 0; i < 4096; ++i)
                            {
                                finite &= std::isfinite (buf.l[i]) && std::isfinite (buf.r[i]);
                                if (blk >= 2) // tras el fundido de entrada de la banda (que deja pasar la señal seca)
                                    peak = std::max ({ peak, std::abs (buf.l[i]), std::abs (buf.r[i]) });
                            }
                        }
                        // Cota: entrada de pico 0,5 por la ganancia máxima analítica, con margen para la cresta del ruido
                        // filtrado por resonancias muy estrechas (Q 40). Una inestabilidad daría valores ~1e30 o NaN.
                        const double ratio = peak / std::max (1e-6, 0.5 * maxMag);
                        if (ratio > 16.0)
                            std::printf ("    caso: fs %.0f tipo %d f %.1f q %.3f g %.0f → pico %.3g, máx|H| %.3g\n", fs, t, f0, q, g, peak, maxMag);
                        worstPeak = std::max (worstPeak, ratio);
                        ++cases;
                    }
    metric ("Combinaciones extremas probadas", cases, "");
    metric ("Peor pico / (0,5 · máx|H|)", worstPeak, "");
    CHECK (finite);
    CHECK_LT (worstPeak, 16.0);
}

TEST (Measured_ImpulseResponseMatchesAnalytic_AllSampleRates)
{
    double worst = 0.0;
    for (double fs : kRates)
    {
        BandArray bands {};
        bands[0] = band (FilterType::LowCut, 35, 0, 0.7071, 3);
        bands[1] = band (FilterType::LowShelf, 120, 4, 0.7071);
        bands[2] = band (FilterType::Bell, 300, -5, 2.5);
        bands[3] = band (FilterType::Bell, 2500, 3, 1.2);
        bands[4] = band (FilterType::Notch, 6000, 0, 8.0);
        bands[5] = band (FilterType::HighShelf, 9000, 2.5, 0.9);
        bands[6] = band (FilterType::HighCut, 19000, 0, 0.7071, 5);
        const int N = 1 << 19;
        auto H = measuredResponse (bands, fs, N);
        CurveModel cm;
        cm.set (bands, 1.0, fs);
        for (int k = 1; k < N / 2; k += 7)
        {
            const double f = fs * k / N;
            if (f < 20.0 || f > 20000.0)
                continue;
            const double target = toDb (cm.totalMagnitude (f));
            if (target < -80.0)
                continue;
            worst = std::max (worst, std::abs (toDb (std::abs (H[(size_t) k])) - target));
        }
    }
    metric ("Máx. error medido vs. analítico (20 Hz–20 kHz, 6 frecuencias)", worst, "dB");
    CHECK_LT (worst, 1.0e-6);
}

TEST (Identity_AllBandsOff_BitExact)
{
    auto in = whiteNoise (48000, 1);
    auto out = in;
    FilterEngine e;
    e.prepare (48000.0);
    BandArray bands {};
    e.setBands (bands, 1.0);
    runEngine (e, out, 2, 333);
    CHECK (std::memcmp (in.l.data(), out.l.data(), in.l.size() * sizeof (double)) == 0);
    CHECK (std::memcmp (in.r.data(), out.r.data(), in.r.size() * sizeof (double)) == 0);
}

TEST (Identity_ZeroGainBells_BitExact)
{
    auto in = whiteNoise (48000, 2);
    auto out = in;
    FilterEngine e;
    e.prepare (48000.0);
    BandArray bands {};
    for (int i = 0; i < kMaxBands; ++i)
        bands[(size_t) i] = band (FilterType::Bell, 30.0 * std::pow (1.3, i), 0.0, 0.3 + 0.4 * i);
    e.setBands (bands, 1.0);
    runEngine (e, out, 2, 512);
    CHECK (std::memcmp (in.l.data(), out.l.data(), in.l.size() * sizeof (double)) == 0);
    CHECK (std::memcmp (in.r.data(), out.r.data(), in.r.size() * sizeof (double)) == 0);
}

TEST (Intensity_ScalesGainOnly)
{
    const double fs = 48000.0;
    BandArray bands {};
    bands[0] = band (FilterType::Bell, 1000, 6.0, 1.0);
    bands[1] = band (FilterType::LowCut, 50, 0, 0.7071, 3);
    CurveModel half, full, over;
    half.set (bands, 0.5, fs);
    full.set (bands, 1.0, fs);
    over.set (bands, 1.5, fs);
    CHECK_NEAR (toDb (half.bandMagnitude (0, 1000)), 3.0, 1e-9);
    // Por encima del 100 % la ganancia crece de forma atenuada (effectiveGainDb): 6 dB → 7,5 dB al 150 %
    CHECK_NEAR (toDb (over.bandMagnitude (0, 1000)), 7.5, 1e-9);
    BandArray big {};
    big[0] = band (FilterType::Bell, 1000, 18.0, 1.0);
    CurveModel bigOver, bigFull;
    bigOver.set (big, 1.5, fs);
    CHECK_NEAR (toDb (bigOver.bandMagnitude (0, 1000)), 20.25, 1e-9);
    bigFull.set (big, 1.0, fs);
    CHECK_NEAR (toDb (bigFull.bandMagnitude (0, 1000)), 18.0, 1e-9);
    // Continua y monótona en el 100 %
    CHECK_NEAR (effectiveGainDb (6.0, 1.0 + 1e-9), 6.0, 1e-6);
    CHECK (effectiveGainDb (-6.0, 1.4) < effectiveGainDb (-6.0, 1.2));
    CHECK_NEAR (toDb (half.bandMagnitude (1, 50)), toDb (full.bandMagnitude (1, 50)), 1e-12);
}

TEST (Routing_MidSideLeftRight)
{
    const double fs = 48000.0;
    // Mid +6 dB en 1 kHz con señal solo en Mid (L=R): ambos canales +6 dB; señal solo en Side: sin cambio.
    auto runSine = [&] (Placement pl, double lAmp, double rAmp, double& outL, double& outR)
    {
        FilterEngine e;
        e.prepare (fs);
        BandArray bands {};
        bands[0] = band (FilterType::Bell, 1000, 6.0, 1.0, 1, pl);
        e.setBands (bands, 1.0);
        const int n = 48000;
        StereoBuffer b ((size_t) n);
        for (int i = 0; i < n; ++i)
        {
            const double s = std::sin (2 * kPi * 1000.0 * i / fs);
            b.l[(size_t) i] = lAmp * s;
            b.r[(size_t) i] = rAmp * s;
        }
        runEngine (e, b, 2, 256);
        outL = outR = 0.0;
        for (int i = n / 2; i < n; ++i)
        {
            outL = std::max (outL, std::abs (b.l[(size_t) i]));
            outR = std::max (outR, std::abs (b.r[(size_t) i]));
        }
    };
    const double g6 = std::pow (10.0, 6.0 / 20.0);
    double L, R;
    runSine (Placement::Mid, 0.5, 0.5, L, R);
    CHECK_NEAR (L, 0.5 * g6, 1e-4); CHECK_NEAR (R, 0.5 * g6, 1e-4);
    runSine (Placement::Mid, 0.5, -0.5, L, R);
    CHECK_NEAR (L, 0.5, 1e-4); CHECK_NEAR (R, 0.5, 1e-4);
    runSine (Placement::Side, 0.5, -0.5, L, R);
    CHECK_NEAR (L, 0.5 * g6, 1e-4); CHECK_NEAR (R, 0.5 * g6, 1e-4);
    runSine (Placement::Left, 0.5, 0.5, L, R);
    CHECK_NEAR (L, 0.5 * g6, 1e-4); CHECK_NEAR (R, 0.5, 1e-9);
    runSine (Placement::Right, 0.5, 0.5, L, R);
    CHECK_NEAR (L, 0.5, 1e-9); CHECK_NEAR (R, 0.5 * g6, 1e-4);
}

TEST (BlockSizeInvariance_BitExact)
{
    const double fs = 48000.0;
    auto src = whiteNoise (96000, 3);
    BandArray a {}, b {};
    a[0] = band (FilterType::Bell, 200, -6, 2.0);
    a[1] = band (FilterType::HighShelf, 6000, 4, 0.7);
    a[2] = band (FilterType::LowCut, 40, 0, 0.7071, 4);
    b = a;
    b[0].freqHz = 800; b[0].gainDb = 8;       // movimiento suavizado
    b[1].type = FilterType::Bell;             // cambio estructural (crossfade)
    b[3] = band (FilterType::Notch, 3000, 0, 5); // activación
    const size_t changeAt = 24000;

    auto render = [&] (std::vector<int> blockPattern)
    {
        auto buf = src;
        FilterEngine e;
        e.prepare (fs);
        e.setBands (a, 1.0);
        size_t pos = 0, k = 0;
        bool changed = false;
        while (pos < buf.size())
        {
            if (! changed && pos >= changeAt) { e.setBands (b, 1.0); changed = true; }
            size_t n = (size_t) blockPattern[k++ % blockPattern.size()];
            n = std::min (n, buf.size() - pos);
            if (! changed) n = std::min (n, changeAt - pos);
            double* ch[2] = { buf.l.data() + pos, buf.r.data() + pos };
            e.process (ch, 2, (int) n);
            pos += n;
        }
        return buf;
    };
    auto ref = render ({ 4096 });
    auto odd = render ({ 1, 7, 13, 64, 333, 1024, 5, 2048 });
    CHECK (std::memcmp (ref.l.data(), odd.l.data(), ref.l.size() * sizeof (double)) == 0);
    CHECK (std::memcmp (ref.r.data(), odd.r.data(), ref.r.size() * sizeof (double)) == 0);
}

namespace
{
/** Pico de energía por encima de 6 kHz (filtro de medida LowCut 48 dB/oct) relativo a la amplitud del seno. */
double clickLevelDb (const std::vector<double>& y, double fs, double sineAmp, size_t from)
{
    FilterEngine meas;
    meas.prepare (fs);
    BandArray mb {};
    mb[0] = band (FilterType::LowCut, 6000, 0, 0.7071, 5);
    meas.setBands (mb, 1.0);
    StereoBuffer b (y.size());
    b.l = y;
    runEngine (meas, b, 1, 512);
    double peak = 0.0;
    for (size_t i = from; i < b.size(); ++i)
        peak = std::max (peak, std::abs (b.l[i]));
    return toDb (peak / sineAmp);
}

std::vector<double> sineThroughChange (const BandArray& a, const BandArray& b, double fs, size_t n, size_t changeAt)
{
    FilterEngine e;
    e.prepare (fs);
    e.setBands (a, 1.0);
    StereoBuffer buf (n);
    for (size_t i = 0; i < n; ++i)
        buf.l[i] = 0.5 * std::sin (2 * kPi * 1000.0 * (double) i / fs);
    size_t pos = 0;
    while (pos < n)
    {
        if (pos == changeAt)
            e.setBands (b, 1.0);
        const size_t len = std::min<size_t> (256, n - pos);
        double* ch[2] = { buf.l.data() + pos, buf.r.data() + pos };
        e.process (ch, 1, (int) len);
        pos += len;
    }
    return buf.l;
}
} // namespace

TEST (Transitions_NoClicks)
{
    const double fs = 48000.0;
    const size_t n = 48000, change = 24064;

    BandArray base {};
    base[0] = band (FilterType::Bell, 1000, -12, 1.0);
    // Referencia: misma señal sin cambios (nivel residual por encima de 6 kHz en estado estable)
    const double steady = clickLevelDb (sineThroughChange (base, base, fs, n, change), fs, 0.5, 12000);

    BandArray jump = base; jump[0].gainDb = 12;  // salto de 24 dB instantáneo en el parámetro
    BandArray freqJump = base; freqJump[0].freqHz = 4000; freqJump[0].gainDb = 0;
    BandArray off = base; off[0].enabled = false;
    BandArray typeChange = base; typeChange[0].type = FilterType::LowShelf;
    BandArray cutOn = base; cutOn[1] = band (FilterType::LowCut, 900, 0, 0.7071, 5);

    const double gainClick = clickLevelDb (sineThroughChange (base, jump, fs, n, change), fs, 0.5, 12000);
    const double freqClick = clickLevelDb (sineThroughChange (base, freqJump, fs, n, change), fs, 0.5, 12000);
    const double offClick = clickLevelDb (sineThroughChange (base, off, fs, n, change), fs, 0.5, 12000);
    const double typeClick = clickLevelDb (sineThroughChange (base, typeChange, fs, n, change), fs, 0.5, 12000);
    const double cutClick = clickLevelDb (sineThroughChange (base, cutOn, fs, n, change), fs, 0.5, 12000);

    metric ("Residuo >6 kHz en estado estable (referencia)", steady, "dB");
    metric ("Residuo >6 kHz: salto de ganancia -12→+12 dB", gainClick, "dB");
    metric ("Residuo >6 kHz: salto de frecuencia 1→4 kHz", freqClick, "dB");
    metric ("Residuo >6 kHz: desactivar banda", offClick, "dB");
    metric ("Residuo >6 kHz: cambio de tipo Bell→LowShelf", typeClick, "dB");
    metric ("Residuo >6 kHz: activar LowCut 48 dB/oct en 900 Hz", cutClick, "dB");

    // Un clic audible sobre un seno de 1 kHz deja energía de banda ancha > -40 dB.
    for (double v : { gainClick, freqClick, offClick, typeClick })
        CHECK_LT (v, -60.0);
    CHECK_LT (cutClick, -50.0);
}

TEST (Stability_RandomAutomation_LongSession)
{
    const double fs = 48000.0;
    const size_t seconds = 120;
    std::mt19937 rng (42);
    std::uniform_real_distribution<double> u (0.0, 1.0);
    FilterEngine e;
    e.prepare (fs);
    BandArray bands {};
    StereoBuffer buf (512);
    double peak = 0.0;
    bool finite = true;
    const size_t blocks = (size_t) (seconds * fs / 512);
    for (size_t blk = 0; blk < blocks; ++blk)
    {
        if (blk % 8 == 0)
        {
            for (auto& p : bands)
            {
                p.enabled = u (rng) < 0.6;
                p.type = (FilterType) (int) (u (rng) * (int) FilterType::Count);
                p.freqHz = 10.0 * std::pow (3000.0, u (rng));
                p.gainDb = -30.0 + 60.0 * u (rng);
                p.q = 0.025 * std::pow (1600.0, u (rng));
                p.slope = (int) (u (rng) * kSlopeCount);
                p.placement = (Placement) (int) (u (rng) * 5);
            }
            // Evitar ganancias acumuladas absurdas: limitar a 2 bandas con realce fuerte simultáneo
            e.setBands (bands, 0.5);
        }
        for (size_t i = 0; i < 512; ++i)
        {
            buf.l[i] = 0.1 * (u (rng) * 2 - 1);
            buf.r[i] = 0.1 * (u (rng) * 2 - 1);
        }
        double* ch[2] = { buf.l.data(), buf.r.data() };
        e.process (ch, 2, 512);
        for (size_t i = 0; i < 512; ++i)
        {
            finite &= std::isfinite (buf.l[i]) && std::isfinite (buf.r[i]);
            peak = std::max ({ peak, std::abs (buf.l[i]), std::abs (buf.r[i]) });
        }
    }
    // Silencio: todo debe decaer
    double tail = 0.0;
    for (int blk = 0; blk < (int) (20 * fs / 512); ++blk)
    {
        std::fill (buf.l.begin(), buf.l.end(), 0.0);
        std::fill (buf.r.begin(), buf.r.end(), 0.0);
        double* ch[2] = { buf.l.data(), buf.r.data() };
        e.process (ch, 2, 512);
        tail = 0.0;
        for (size_t i = 0; i < 512; ++i)
            tail = std::max ({ tail, std::abs (buf.l[i]), std::abs (buf.r[i]) });
    }
    metric ("Pico de salida en 120 s de automatización aleatoria", peak, "lin");
    metric ("Nivel residual tras 20 s de silencio", toDb (tail), "dBFS");
    CHECK (finite);
    CHECK_LT (peak, 1.0e4);
    CHECK_LT (toDb (tail), -200.0);
}

TEST (Distortion_AndNoise_BelowNumericalFloor)
{
    // Seno centrado en un bin -> sin fugas con ventana rectangular. Todo lo que no sea el bin
    // fundamental es distorsión o ruido añadido por el motor.
    const double fs = 48000.0;
    const int N = 1 << 16;
    const int bin = 1365; // ≈ 999.8 Hz
    const double f = fs * bin / N;
    BandArray bands {};
    for (int i = 0; i < kMaxBands; ++i)
        bands[(size_t) i] = band (i % 3 == 0 ? FilterType::Bell : (i % 3 == 1 ? FilterType::LowShelf : FilterType::HighShelf),
                                  40.0 * std::pow (1.28, i), (i % 2 ? 4.0 : -4.0), 0.8);
    FilterEngine e;
    e.prepare (fs);
    e.setBands (bands, 1.0);
    const size_t settle = (size_t) (3 * fs);
    StereoBuffer buf (settle + (size_t) N);
    for (size_t i = 0; i < buf.size(); ++i)
        buf.l[i] = 0.5 * std::sin (2 * kPi * f * (double) i / fs);
    runEngine (e, buf, 1, 480);
    std::vector<double> tail (buf.l.begin() + (long) settle, buf.l.end());
    auto X = spectrum (tail, N);
    double fund = std::norm (X[(size_t) bin]), rest = 0.0;
    for (int k = 1; k < N / 2; ++k)
        if (k != bin)
            rest += std::norm (X[(size_t) k]);
    const double thdn = 10.0 * std::log10 (rest / fund);
    metric ("THD+N con 24 bandas activas (seno 1 kHz)", thdn, "dB");
    CHECK_LT (thdn, -200.0);
}

TEST (RealTime_NoAllocationsInProcess)
{
    FilterEngine e;
    e.prepare (48000.0);
    auto buf = whiteNoise (48000, 9);
    BandArray bands {};
    for (int i = 0; i < kMaxBands; ++i)
        bands[(size_t) i] = band ((FilterType) (i % 6), 30.0 * std::pow (1.32, i), 3.0, 1.0, i % kSlopeCount,
                                  (Placement) (i % 5));
    trackAllocations() = true;
    allocationCount() = 0;
    for (int rep = 0; rep < 20; ++rep)
    {
        bands[(size_t) (rep % kMaxBands)].gainDb = -bands[(size_t) (rep % kMaxBands)].gainDb;
        bands[(size_t) ((rep + 3) % kMaxBands)].type = (FilterType) (rep % 6);
        e.setBands (bands, 1.0);
        double* ch[2] = { buf.l.data(), buf.r.data() };
        e.process (ch, 2, 2400);
    }
    trackAllocations() = false;
    metric ("Asignaciones de memoria durante process()", (double) allocationCount().load(), "");
    CHECK (allocationCount().load() == 0);
}
