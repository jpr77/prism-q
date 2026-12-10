// Banco de comprobación con grabaciones reales (no incluidas en el repositorio).
// Se ejecuta solo si PRISM_REAL_AUDIO_DIR apunta a la carpeta con los WAV de los ejemplos de librosa
// (github.com/librosa/data, licencias CC; ver docs/TEST_REPORT.md). Es un conjunto pequeño (13 archivos):
// sirve para detectar errores gruesos, NO es una medida de precisión representativa.
#include <cstdlib>
#include <filesystem>

#include "../core/TestFramework.h"
#include "analysis/AnalysisEngine.h"
#include "analysis/WavReader.h"

using namespace prism::analysis;

TEST (RealAudio_SanitySet)
{
    const char* dir = std::getenv ("PRISM_REAL_AUDIO_DIR");
    if (dir == nullptr) { std::printf ("    (omitida: PRISM_REAL_AUDIO_DIR no definido)\n"); return; }

    static VggTagger tagger;
    { PqnnFile f; auto b = readFileBytes (PRISM_MODEL_PATH); f.parse (b.data(), b.size()); tagger.load (f); }

    using I = Instrument;
    struct Case { const char* prefix; std::vector<I> accepted; };
    const std::vector<Case> cases = {
        { "198-209-0000", { I::FemaleVocal } },
        { "3436-172162-0000", { I::MaleVocal } },
        { "5703-47212-0000", { I::MaleVocal } },
        { "Hungarian_Dance", { I::Strings } },
        { "442789__lena-orsa", { I::Piano } },
        { "snare-accelerate", { I::Snare } },
        { "sorohanro_-_solo-trumpet", { I::Winds } },
        { "admiralbob77_-_Choice", { I::DrumKit, I::FullMix } },
        { "Karissa_Hobbs", { I::FullMix } },
        { "Kevin_MacLeod_-_Vibe_Ace", { I::FullMix } },
        { "Kevin_MacLeod_-_P_I_Tchaikovsky", { I::Strings, I::Keys, I::Winds, I::FullMix } },
        { "147793__setuniman__sweet-waltz", { I::Synth, I::Pad, I::Keys, I::FullMix, I::Winds } },
    };
    int ok = 0, total = 0;
    for (const auto& c : cases)
    {
        std::string path;
        for (const auto& e : std::filesystem::directory_iterator (dir))
            if (e.path().filename().string().rfind (c.prefix, 0) == 0) { path = e.path().string(); break; }
        if (path.empty()) continue;
        std::vector<float> l, r;
        double fs = 0;
        if (! readWav (path, l, r, fs)) continue;
        const size_t maxLen = (size_t) (20 * fs);
        if (l.size() > maxLen) { l.resize (maxLen); if (! r.empty()) r.resize (maxLen); }
        const auto res = analyze (l, r, fs, tagger);
        const auto got = res.classification.best;
        const bool good = std::find (c.accepted.begin(), c.accepted.end(), got) != c.accepted.end();
        ok += good; ++total;
        std::printf ("    %s %-32s → %-18s %.2f   (esperado: %s)\n", good ? "✓" : "✗", c.prefix, instrumentName (got),
                     res.classification.confidence, instrumentName (c.accepted[0]));
        if (! good)
        {
            const auto& sp = res.spectrum;
            std::printf ("        perc %.2f TE %.2f isol %.2f decay %.0f var %.2f | low %.2f high %.2f cent %.0f bw %.0f | f0 %.0f voiced %.2f aper %.2f\n",
                         sp.percussiveRatio, sp.transientEnergy, sp.isolatedDecayRatio, sp.decayMs, sp.onsetTimbreSpreadOct,
                         sp.bands.sub + sp.bands.bass, sp.highEnergyRatio, sp.centroidHz, sp.bandwidthHz,
                         res.pitch.medianF0, res.pitch.voicedRatio, res.pitch.meanAperiodicity);
        }
        for (const auto& f : res.findings)
            if (f.severity >= 0.3) std::printf ("        [%.2f] %s\n", f.severity, f.text.c_str());
    }
    prismtest::metric ("Grabaciones reales clasificadas de forma aceptable", ok, (std::string ("de ") + std::to_string (total)).c_str());
    CHECK (total == 0 || ok * 10 >= total * 8);
}
