#include "DynamicsAdvisor.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "AnalysisEngine.h"
#include "core/Svf.h"

namespace prism::analysis
{
namespace
{
    constexpr double kPi = 3.14159265358979323846;
    constexpr double kAttMs = 5.0, kRelMs = 100.0; // balística del perfil (intermedia entre los tipos de problema)
    constexpr double kFrameSec = 0.010;

    float percentile (std::vector<float> v, double q)
    {
        if (v.empty()) return -144.0f;
        const size_t k = (size_t) std::clamp (q * (double) (v.size() - 1), 0.0, (double) (v.size() - 1));
        std::nth_element (v.begin(), v.begin() + (long) k, v.end());
        return v[k];
    }

    struct Ballistics
    {
        double att, rel;
    };

    // Tiempos por tipo de problema (DSP_SPEC): sibilancia rápida, graves lentos.
    Ballistics ballisticsFor (FindingType t)
    {
        switch (t)
        {
            case FindingType::Sibilance:   return { 2.0, 80.0 };
            case FindingType::Harshness:   return { 5.0, 120.0 };
            case FindingType::BassBuildup: return { 20.0, 250.0 };
            default:                       return { 10.0, 150.0 };
        }
    }

    const char* problemName (FindingType t)
    {
        switch (t)
        {
            case FindingType::Sibilance:   return "la sibilancia";
            case FindingType::Harshness:   return "la dureza";
            case FindingType::BassBuildup: return "la acumulación de graves";
            case FindingType::Resonance:   return "la resonancia";
            default:                       return "el problema";
        }
    }
} // namespace

LevelProfile computeLevelProfile (const std::vector<float>& left, const std::vector<float>& right, double fs)
{
    LevelProfile prof;
    if (left.empty() || fs <= 0)
        return prof;
    const bool stereo = right.size() == left.size();
    const size_t n = left.size();
    const size_t frame = std::max<size_t> (1, (size_t) (kFrameSec * fs));
    const size_t numFrames = n / frame;
    if (numFrames < 20)
        return prof;

    // Fotogramas de silencio (nivel de banda ancha 50 dB por debajo del máximo): no cuentan en los percentiles.
    std::vector<float> broad (numFrames, 0.0f);
    for (size_t f = 0; f < numFrames; ++f)
    {
        float m = 0;
        for (size_t i = f * frame; i < (f + 1) * frame; ++i)
            m = std::max ({ m, std::abs (left[i]), stereo ? std::abs (right[i]) : 0.0f });
        broad[f] = m;
    }
    const float maxBroad = *std::max_element (broad.begin(), broad.end());
    const float gate = maxBroad * std::pow (10.0f, -50.0f / 20.0f);
    {
        std::vector<float> b;
        for (size_t f = 10; f < numFrames; ++f)
            if (broad[f] > gate) b.push_back (20.0f * std::log10 (broad[f] + 1e-12f));
        if (b.size() < 10)
            return prof;
        prof.broadP50 = percentile (b, 0.50);
        prof.broadP90 = percentile (b, 0.90);
        prof.hasBroad = true;
    }

    const double attC = std::exp (-1000.0 / (kAttMs * fs)), relC = std::exp (-1000.0 / (kRelMs * fs));
    for (double fc = 25.0; fc < std::min (20000.0, 0.45 * fs); fc *= std::pow (2.0, 1.0 / 3.0))
    {
        // El mismo detector que EqBand (pasa-banda SVF de pico unidad + retención de pico + polo de ataque)
        SectionCoeffs c;
        c.order = 2;
        c.g = std::tan (kPi * fc / fs);
        c.k = 1.0 / kProfileQ;
        c.m0 = 0.0; c.m1 = c.k; c.m2 = 0.0;
        c.finalise();
        SectionState s0, s1;
        double peak = 0, env = 0;
        std::vector<float> levels;
        levels.reserve (numFrames);
        for (size_t f = 0; f < numFrames; ++f)
        {
            double fmax = 0;
            for (size_t i = f * frame; i < (f + 1) * frame; ++i)
            {
                double r = std::abs (processSection (c, s0, (double) left[i]));
                if (stereo) r = std::max (r, std::abs (processSection (c, s1, (double) right[i])));
                peak = std::max (r, peak * relC);
                env = peak > env ? peak + attC * (env - peak) : peak;
                fmax = std::max (fmax, env);
            }
            if (broad[f] > gate && f > 10) // los primeros 100 ms: el detector aún se está cargando
                levels.push_back ((float) (20.0 * std::log10 (fmax + 1e-12)));
        }
        if (levels.size() < 10)
            continue;
        prof.freqs.push_back ((float) fc);
        prof.p50.push_back (percentile (levels, 0.50));
        prof.p90.push_back (percentile (levels, 0.90));
        prof.p99.push_back (percentile (levels, 0.99));
    }
    return prof;
}

std::vector<DynamicsAdvice> adviseDynamics (BandArray& bands, int numBands, const LevelProfile& profile,
                                            const std::vector<Finding>& findings, const std::vector<Resonance>& resonances)
{
    std::vector<DynamicsAdvice> out;
    if (! profile.valid())
        return out;

    for (int b = 0; b < std::min (numBands, kMaxBands); ++b)
    {
        auto& p = bands[(size_t) b];
        if (! p.enabled || p.dynamic || ! typeSupportsDynamics (p.type) || p.gainDb > -1.0)
            continue;

        // Hallazgo asociado (el de mayor severidad cuya zona contiene la frecuencia de la banda)
        const Finding* finding = nullptr;
        for (const auto& f : findings)
        {
            const bool canBeIntermittent = f.type == FindingType::Sibilance || f.type == FindingType::Harshness
                                           || f.type == FindingType::Resonance || f.type == FindingType::BassBuildup;
            if (! canBeIntermittent || f.freqHi <= 0)
                continue;
            if (p.freqHz >= f.freqLo / 1.12 && p.freqHz <= f.freqHi * 1.12 && (! finding || f.severity > finding->severity))
                finding = &f;
        }
        // Resonancias: también las del informe aunque no generen un hallazgo propio
        const Resonance* res = nullptr;
        for (const auto& r : resonances)
            if (std::abs (std::log2 (r.freqHz / p.freqHz)) < 1.0 / 6.0 && (! res || r.severity > res->severity))
                res = &r;
        FindingType type;
        if (finding) type = finding->type;
        else if (res) type = FindingType::Resonance;
        else continue; // sin problema medido asociado: no se inventa una dinámica
        if (type == FindingType::Resonance && res && res->persistence >= 0.6)
            continue; // resonancia constante → corrección estática (DSP_SPEC)

        // Perfil en la frecuencia de la banda (1/3 de octava más cercana)
        size_t k = 0;
        double best = 1e9;
        for (size_t i = 0; i < profile.freqs.size(); ++i)
            if (const double d = std::abs (std::log2 (profile.freqs[i] / p.freqHz)); d < best) { best = d; k = i; }
        if (best > 0.5)
            continue;
        const double p50 = profile.p50[k], p90 = profile.p90[k];
        const double spread = p90 - p50;
        if (spread < 6.0)
            continue; // el nivel de la región apenas varía: el problema es constante → estática
        // La región debe variar MÁS que la señal completa: si todo sube y baja a la vez (golpes de batería, sílabas),
        // la variación es la propia música y no un problema que aparece de vez en cuando.
        const double broadSpread = profile.broadP90 - profile.broadP50;
        if (spread - broadSpread < 3.0)
            continue;

        // Umbral: un cuarto del camino entre los momentos normales y los fuertes. El perfil se mide con un
        // pasa-banda de 1/3 de octava; para ruido (sibilancia, dureza) el nivel que ve el detector de la banda
        // cambia con su ancho (10·log10 de la razón de Q). Para material tonal (resonancias, graves) no.
        double thr = p50 + 0.25 * spread;
        const bool noiseLike = type == FindingType::Sibilance || type == FindingType::Harshness;
        if (noiseLike && p.type == FilterType::Bell)
            thr += 10.0 * std::log10 (kProfileQ / std::clamp (p.q, kMinQ, kMaxQ));
        const auto bal = ballisticsFor (type);

        const double proposed = p.gainDb;
        p.dynamic = true;
        p.dynThresholdDb = std::clamp (thr, kMinDynThresholdDb, kMaxDynThresholdDb);
        p.dynRangeDb = std::clamp (proposed, -kMaxDynRangeDb, 0.0);
        p.dynRatio = 4.0;
        p.dynAttackMs = bal.att;
        p.dynReleaseMs = bal.rel;
        p.gainDb = 0.0;

        char buf[400];
        std::snprintf (buf, sizeof (buf),
                       "Banda dinámica en %.0f Hz: el nivel de esa región varía %.1f dB entre los momentos normales y los fuertes "
                       "(p50 %.1f dBFS, p90 %.1f dBFS), %.1f dB más que la señal completa, así que %s es intermitente. "
                       "Recorta hasta %.1f dB solo por encima de %.1f dBFS y deja intactos los momentos en que no aparece.",
                       p.freqHz, spread, p50, p90, spread - broadSpread, problemName (type), proposed, p.dynThresholdDb);
        out.push_back ({ b, buf });
    }
    return out;
}

} // namespace prism::analysis
