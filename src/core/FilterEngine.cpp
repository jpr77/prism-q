#include "FilterEngine.h"

#include <algorithm>

namespace prism
{
void FilterEngine::prepare (double sampleRate) noexcept
{
    fs = sampleRate;
    sampleCounter = 0;
    for (auto& b : bands)
        b.prepare (fs);
}

void FilterEngine::reset() noexcept
{
    for (auto& b : bands)
        b.reset();
}

void FilterEngine::setBands (const BandArray& params, double intensity) noexcept
{
    for (size_t i = 0; i < bands.size(); ++i)
        bands[i].setTarget (params[i], intensity);
}

bool FilterEngine::anyBandActive() const noexcept
{
    return std::any_of (bands.begin(), bands.end(), [] (const EqBand& b) { return b.isActive(); });
}

void FilterEngine::process (double* const* ch, int numCh, int numSamples) noexcept
{
    numCh = std::clamp (numCh, 1, kMaxChannels);

    for (auto& band : bands)
    {
        int pos = 0;
        while (pos < numSamples)
        {
            const auto phase = (int) ((sampleCounter + (std::uint64_t) pos) % kControlInterval);
            if (phase == 0)
                band.controlTick();

            const int len = std::min (kControlInterval - phase, numSamples - pos);
            band.process (ch, numCh, pos, len);
            pos += len;
        }
    }

    sampleCounter += (std::uint64_t) numSamples;
}

} // namespace prism
