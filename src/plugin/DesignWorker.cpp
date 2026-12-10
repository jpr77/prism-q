#include "DesignWorker.h"

#include "core/AutoGain.h"
#include "core/FirDesigner.h"

namespace prism
{
bool IrHandoff::publish (IrPackage&& p)
{
    int expected = Free;
    if (! state.compare_exchange_strong (expected, Writing))
    {
        expected = Ready; // reemplazar un paquete que el audio aún no tomó
        if (! state.compare_exchange_strong (expected, Writing))
            return false;
    }
    slot = std::move (p);
    state.store (Ready, std::memory_order_release);
    return true;
}

IrPackage* IrHandoff::tryAcquire() noexcept
{
    int expected = Ready;
    if (state.compare_exchange_strong (expected, Taking, std::memory_order_acquire))
        return &slot;
    return nullptr;
}

void IrHandoff::release() noexcept { state.store (Free, std::memory_order_release); }

//==============================================================================
DesignWorker::DesignWorker (params::Snapshotter& s, IrHandoff& h, const CompareSlots* cmp)
    : juce::Thread ("PRISM Q design"), snapshot (s), handoff (h), compare (cmp)
{
}

DesignWorker::~DesignWorker() { stop(); }

void DesignWorker::configure (double sampleRate, int numChannels)
{
    fs.store (sampleRate);
    channels.store (juce::jlimit (1, 2, numChannels));
    requestUpdate();
}

void DesignWorker::start()
{
    if (! isThreadRunning())
        startThread (juce::Thread::Priority::low);
}

void DesignWorker::stop() { stopThread (2000); }

void DesignWorker::run()
{
    while (! threadShouldExit())
    {
        if (version.load() != doneVersion)
        {
            const int v = version.load();
            designNow();
            doneVersion = v;
        }
        wait (40); // también limita la frecuencia de rediseño mientras se arrastra un nodo
    }
}

void DesignWorker::designNow()
{
    const double rate = fs.load();
    const int numCh = channels.load();

    BandArray bands {};
    snapshot.readBands (bands);
    {
        // Auto gain con las bandas del usuario (no con la curva que suena durante una comparación)
        std::optional<double> change;
        {
            std::lock_guard<std::mutex> l (estimatorLock);
            if (estimator) change = estimator (bands, snapshot.intensity());
        }
        CurveModel userCurve;
        userCurve.set (bands, snapshot.intensity(), rate);
        autoGainDb.store ((float) (change ? juce::jlimit (-24.0, 24.0, -*change) : estimateAutoGainDb (userCurve, numCh)));
    }
    if (compare != nullptr)
    {
        float unused = 0.0f;
        compare->read (bands, unused); // durante la comparación se diseña la curva que está sonando
    }
    CurveModel curve;
    curve.set (bands, snapshot.intensity(), rate);

    LinearPhaseSet set;
    designLinearPhaseSet (curve, numCh, linearPhaseLength (rate), set);

    IrPackage pkg;
    pkg.sampleRate = rate;
    pkg.latency = set.latency;
    pkg.needsCross = numCh == 2 && set.needsCross;
    pkg.direct.setSize (numCh, set.length);
    for (int i = 0; i < set.length; ++i)
    {
        pkg.direct.setSample (0, i, (float) set.hLL[(size_t) i]);
        if (numCh == 2)
            pkg.direct.setSample (1, i, (float) set.hRR[(size_t) i]);
    }
    if (pkg.needsCross)
    {
        pkg.cross.setSize (2, set.length);
        for (int i = 0; i < set.length; ++i)
        {
            pkg.cross.setSample (0, i, (float) set.hRL[(size_t) i]); // R -> L
            pkg.cross.setSample (1, i, (float) set.hLR[(size_t) i]); // L -> R
        }
    }
    else
    {
        pkg.cross.setSize (2, 1);
        pkg.cross.clear();
    }

    while (! threadShouldExit() && ! handoff.publish (std::move (pkg)))
        wait (2);
    designs.fetch_add (1);
}

} // namespace prism
