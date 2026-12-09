#include "EqBand.h"

#include <algorithm>
#include <cmath>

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
    p.gainDb = curGainDb;
    p.q = std::exp (curLogQ);
    designBand (p, 1.0, fs, designTo);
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

    if (changed)
    {
        // Interpolar desde los coeficientes actuales hasta los nuevos durante el próximo intervalo
        designFrom = design;
        redesign();
        interpRemaining = kControlInterval;
    }
}

template <bool Simple>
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
                l[n] = blend (l[n], runCascade (design, state[0], l[n]));
                r[n] = blend (r[n], runCascade (design, state[1], r[n]));
            }
            break;
        case Placement::Left:
            for (int n = start; n < end; ++n)
            {
                advanceMix();
                l[n] = blend (l[n], runCascade (design, state[0], l[n]));
            }
            break;
        case Placement::Right:
            for (int n = start; n < end; ++n)
            {
                advanceMix();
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

    if (fadeDir == 0 && mix >= 1.0 && interpRemaining == 0)
        processRange<true> (ch, numCh, start, len);
    else
        processRange<false> (ch, numCh, start, len);
}

template void EqBand::processRange<true> (double* const*, int, int, int) noexcept;
template void EqBand::processRange<false> (double* const*, int, int, int) noexcept;

} // namespace prism
