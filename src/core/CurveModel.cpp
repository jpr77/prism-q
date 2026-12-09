#include "CurveModel.h"

#include <algorithm>
#include <cmath>

namespace prism
{
void CurveModel::set (const BandArray& bands, double intensity, double sampleRate)
{
    fs = sampleRate;
    params = bands;
    for (size_t i = 0; i < params.size(); ++i)
        if (params[i].enabled)
            designBand (params[i], intensity, fs, designs[i]);
}

bool CurveModel::anyEnabled() const noexcept
{
    return std::any_of (params.begin(), params.end(), [] (const BandParams& p) { return p.enabled; });
}

double CurveModel::bandMagnitude (int band, double freqHz) const noexcept
{
    if (! params[(size_t) band].enabled)
        return 1.0;
    const double w = 2.0 * 3.14159265358979323846 * std::clamp (freqHz, 0.0, 0.5 * fs) / fs;
    return std::abs (designs[(size_t) band].response (w));
}

DomainMagnitudes CurveModel::domains (double freqHz) const noexcept
{
    DomainMagnitudes d;
    for (int i = 0; i < kMaxBands; ++i)
    {
        const auto& p = params[(size_t) i];
        if (! p.enabled)
            continue;
        const double m = bandMagnitude (i, freqHz);
        switch (p.placement)
        {
            case Placement::Stereo: d.left *= m; d.right *= m; d.mono *= m; break;
            case Placement::Left:   d.left *= m; d.mono *= m; break;
            case Placement::Right:  d.right *= m; d.mono *= m; break;
            case Placement::Mid:    d.mid *= m; d.mono *= m; break;
            case Placement::Side:   d.side *= m; break;
            case Placement::Count:
            default: break;
        }
    }
    return d;
}

double CurveModel::totalMagnitude (double freqHz) const noexcept
{
    double m = 1.0;
    for (int i = 0; i < kMaxBands; ++i)
        if (params[(size_t) i].enabled)
            m *= bandMagnitude (i, freqHz);
    return m;
}

} // namespace prism
