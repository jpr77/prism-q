#include "EqBand.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace prism
{
namespace
{
    constexpr double kSmoothingSeconds = 0.020; // constante de tiempo del suavizado
    constexpr double kFadeSeconds = 0.010;      // duración del crossfade estructural
    constexpr double kEpsLog = 1.0e-6;
    constexpr double kEpsDb = 1.0e-5;

    inline double effectiveGain (const BandParams& p, double intensity) noexcept
    {
        return typeHasGain (p.type) ? p.gainDb * intensity : 0.0;
    }

    inline bool approach (double& cur, double target, double alpha, double eps) noexcept
    {
        const double d = target - cur;
        if (d == 0.0)
            return false;
        if (std::abs (d) <= eps)
            cur = target;
        else
            cur += (1.0 - alpha) * d;
        return true;
    }

    inline double runCascade (const BandDesign& d, SectionState* st, double x) noexcept
    {
        for (int i = 0; i < d.numSections; ++i)
            x = processSection (d.sections[i], st[i], x);
        return x;
    }
} // namespace

void EqBand::prepare (double sampleRate) noexcept
{
    fs = sampleRate;
    smoothAlpha = std::exp (-(double) kControlInterval / (kSmoothingSeconds * fs));
    fadeStep = 1.0 / std::max (1.0, kFadeSeconds * fs);
    structureValid = false;
    mix = 0.0;
    fadeDir = 0;
    reset();
}

void EqBand::reset() noexcept
{
    for (auto& chState : state)
        for (auto& s : chState)
            s.reset();
    for (auto& d : detState)
        d.reset();
    env = peak = 0.0;
    dynDb = 0.0;
}

void EqBand::setTarget (const BandParams& p, double intensity) noexcept
{
    target = p;
    targetIntensity = intensity;
}

void EqBand::applyStructureAndSnap() noexcept
{
    structure = target;
    structureValid = true;
    curLogF = std::log (std::clamp (target.freqHz, kMinFreq, kMaxFreq));
    curGainDb = effectiveGain (target, targetIntensity);
    curLogQ = std::log (std::clamp (target.q, kMinQ, kMaxQ));
    reset();
    redesign();
    design = designTo;
    interpRemaining = 0;
}

void EqBand::redesign() noexcept
{
    BandParams p = structure;
    p.freqHz = std::exp (curLogF);
    p.gainDb = curGainDb + dynDb * targetIntensity;
    p.q = std::exp (curLogQ);
    designBand (p, 1.0, fs, designTo);
    updateDetector();
}

void EqBand::updateDetector() noexcept
{
    // Pasa-banda de pico unidad (Bell), pasa-bajos (Low Shelf) o pasa-altos (High Shelf) de 2.º orden en f y Q actuales.
    const double f = std::min (std::exp (curLogF), 0.49 * fs);
    SectionCoeffs c;
    c.order = 2;
    c.g = std::tan (3.14159265358979323846 * f / fs);
    switch (structure.type)
    {
        case FilterType::LowShelf:  c.k = 1.4142135623730951; c.m0 = 0.0; c.m1 = 0.0; c.m2 = 1.0; break;
        case FilterType::HighShelf: c.k = 1.4142135623730951; c.m0 = 1.0; c.m1 = -c.k; c.m2 = -1.0; break;
        default:                    c.k = 1.0 / std::exp (curLogQ); c.m0 = 0.0; c.m1 = c.k; c.m2 = 0.0; break;
    }
    c.finalise();
    detCoeffs = c;
}

double EqBand::getDetectorLevelDb() const noexcept
{
    return dynRunning ? 20.0 * std::log10 (env + 1.0e-30) : -std::numeric_limits<double>::infinity();
}

double EqBand::gainComputer() const noexcept
{
    const double level = 20.0 * std::log10 (env + 1.0e-30);
    const double over = level - std::clamp (target.dynThresholdDb, kMinDynThresholdDb, kMaxDynThresholdDb);
    constexpr double knee = 6.0;
    double e;
    if (over <= -0.5 * knee)
        e = 0.0;
    else if (over < 0.5 * knee)
        e = (over + 0.5 * knee) * (over + 0.5 * knee) / (2.0 * knee);
    else
        e = over;
    const double ratio = std::clamp (target.dynRatio, kMinDynRatio, kMaxDynRatio);
    const double range = std::clamp (target.dynRangeDb, -kMaxDynRangeDb, kMaxDynRangeDb);
    const double mag = std::min (std::abs (range), e * (1.0 - 1.0 / ratio));
    return range < 0.0 ? -mag : mag;
}

// Detector de pico en dos etapas: retención de pico con caída exponencial (τ = liberación) y, sobre ella, un polo
// de subida (τ = ataque). Con señales tonales la constante de tiempo efectiva coincide con la nominal (un detector
// de un solo polo sobre la señal rectificada solo "carga" cerca de las crestas y resulta varias veces más lento).
inline void EqBand::detect (double x) noexcept
{
    const double r = std::abs (processSection (detCoeffs, detState[0], x));
    peak = std::max (r, peak * relCoef);
    env = peak > env ? peak + attCoef * (env - peak) : peak;
}

inline void EqBand::detect (double a, double b) noexcept
{
    const double r = std::max (std::abs (processSection (detCoeffs, detState[0], a)),
                               std::abs (processSection (detCoeffs, detState[1], b)));
    peak = std::max (r, peak * relCoef);
    env = peak > env ? peak + attCoef * (env - peak) : peak;
}

void EqBand::stepInterpolation() noexcept
{
    if (interpRemaining <= 0)
        return;
    --interpRemaining;
    if (interpRemaining == 0)
    {
        design = designTo;
        return;
    }
    const double t = 1.0 - (double) interpRemaining / (double) kControlInterval;
    for (int i = 0; i < design.numSections; ++i)
    {
        auto& s = design.sections[i];
        const auto& a = designFrom.sections[i];
        const auto& b = designTo.sections[i];
        s.g = a.g + t * (b.g - a.g);
        s.k = a.k + t * (b.k - a.k);
        s.m0 = a.m0 + t * (b.m0 - a.m0);
        s.m1 = a.m1 + t * (b.m1 - a.m1);
        s.m2 = a.m2 + t * (b.m2 - a.m2);
        s.finalise();
    }
}

void EqBand::controlTick() noexcept
{
    const bool structureChange = ! structureValid || ! target.sameStructure (structure);

    if (structureChange || ! target.enabled)
    {
        if (mix > 0.0)
        {
            fadeDir = -1; // primero desvanecer la banda actual
        }
        else
        {
            fadeDir = 0;
            if (target.enabled)
            {
                applyStructureAndSnap();
                fadeDir = +1;
            }
            return;
        }
    }
    else if (mix < 1.0)
    {
        fadeDir = +1;
    }

    // Suavizado en dominios perceptuales: log-frecuencia, dB, log-Q
    const double tF = std::log (std::clamp (target.freqHz, kMinFreq, kMaxFreq));
    const double tG = effectiveGain (target, targetIntensity);
    const double tQ = std::log (std::clamp (target.q, kMinQ, kMaxQ));

    bool changed = approach (curLogF, tF, smoothAlpha, kEpsLog);
    changed |= approach (curGainDb, tG, smoothAlpha, kEpsDb);
    changed |= approach (curLogQ, tQ, smoothAlpha, kEpsLog);

    // Dinámica: Δ sale del detector (que ya tiene la balística); al desactivarla, Δ vuelve a 0 con la liberación.
    const bool wanted = dynamicsWanted();
    if (wanted || dynDb != 0.0)
    {
        if (! dynRunning)
        {
            dynRunning = true;
            updateDetector();
        }
        const double attMs = std::clamp (target.dynAttackMs, kMinDynAttackMs, kMaxDynAttackMs);
        const double relMs = std::clamp (target.dynReleaseMs, kMinDynReleaseMs, kMaxDynReleaseMs);
        if (attMs != lastAttMs) { attCoef = std::exp (-1000.0 / (attMs * fs)); lastAttMs = attMs; }
        if (relMs != lastRelMs) { relCoef = std::exp (-1000.0 / (relMs * fs)); lastRelMs = relMs; }

        double next;
        if (wanted)
            next = gainComputer();
        else
        {
            next = dynDb * std::pow (relCoef, (double) kControlInterval);
            if (std::abs (next) < 1.0e-3)
                next = 0.0;
        }
        if (std::abs (next - dynDb) > 0.005 || (next == 0.0 && dynDb != 0.0))
        {
            dynDb = next;
            changed = true;
        }
    }
    else if (dynRunning)
    {
        dynRunning = false;
        env = peak = 0.0;
        for (auto& d : detState)
            d.reset();
    }

    if (changed)
    {
        // Interpolar desde los coeficientes actuales hasta los nuevos durante el próximo intervalo
        designFrom = design;
        redesign();
        interpRemaining = kControlInterval;
    }
}

template <bool Simple, bool Dyn>
void EqBand::processRange (double* const* ch, int numCh, int start, int len) noexcept
{
    const int end = start + len;
    const auto place = structure.placement;

    auto blend = [this] (double dry, double wet) noexcept
    {
        if constexpr (Simple)
            return wet;
        else
            return mix >= 1.0 ? wet : dry + mix * (wet - dry);
    };

    auto advanceMix = [this]() noexcept
    {
        if constexpr (! Simple)
        {
            stepInterpolation();
            mix += (double) fadeDir * fadeStep;
            if (mix >= 1.0) { mix = 1.0; fadeDir = 0; }
            else if (mix <= 0.0) { mix = 0.0; fadeDir = 0; }
        }
    };

    if (numCh == 1)
    {
        if (place == Placement::Side)
            return; // en mono no hay componente lateral
        double* x = ch[0];
        for (int n = start; n < end; ++n)
        {
            advanceMix();
            if constexpr (Dyn) detect (x[n]);
            x[n] = blend (x[n], runCascade (design, state[0], x[n]));
        }
        return;
    }

    double* l = ch[0];
    double* r = ch[1];

    switch (place)
    {
        case Placement::Stereo:
            for (int n = start; n < end; ++n)
            {
                advanceMix();
                if constexpr (Dyn) detect (l[n], r[n]);
                l[n] = blend (l[n], runCascade (design, state[0], l[n]));
                r[n] = blend (r[n], runCascade (design, state[1], r[n]));
            }
            break;
        case Placement::Left:
            for (int n = start; n < end; ++n)
            {
                advanceMix();
                if constexpr (Dyn) detect (l[n]);
                l[n] = blend (l[n], runCascade (design, state[0], l[n]));
            }
            break;
        case Placement::Right:
            for (int n = start; n < end; ++n)
            {
                advanceMix();
                if constexpr (Dyn) detect (r[n]);
                r[n] = blend (r[n], runCascade (design, state[1], r[n]));
            }
            break;
        case Placement::Mid:
        case Placement::Side:
        {
            const bool mid = place == Placement::Mid;
            for (int n = start; n < end; ++n)
            {
                advanceMix();
                double m = 0.5 * (l[n] + r[n]);
                double s = 0.5 * (l[n] - r[n]);
                if constexpr (Dyn) detect (mid ? m : s);
                if (mid)
                    m = blend (m, runCascade (design, state[0], m));
                else
                    s = blend (s, runCascade (design, state[0], s));
                l[n] = m + s;
                r[n] = m - s;
            }
            break;
        }
        case Placement::Count:
        default:
            break;
    }
}

void EqBand::process (double* const* ch, int numCh, int start, int len) noexcept
{
    if (! isActive() || len <= 0)
        return;

    const bool simple = fadeDir == 0 && mix >= 1.0 && interpRemaining == 0;
    if (dynRunning)
    {
        if (simple) processRange<true, true> (ch, numCh, start, len);
        else        processRange<false, true> (ch, numCh, start, len);
    }
    else
    {
        if (simple) processRange<true, false> (ch, numCh, start, len);
        else        processRange<false, false> (ch, numCh, start, len);
    }
}

} // namespace prism
