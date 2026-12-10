// Herramienta de línea de comandos: analiza un WAV con el mismo motor que el plugin.
//   prism_analyze <modelo.pqnn> <archivo.wav> [segundos]
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

#include "analysis/AnalysisEngine.h"
#include "analysis/CandidateGenerator.h"
#include "analysis/WavReader.h"

using namespace prism::analysis;

int main (int argc, char** argv)
{
    if (argc < 3) { std::printf ("uso: prism_analyze modelo.pqnn archivo.wav [segundos]\n"); return 1; }
    PqnnFile file;
    auto bytes = readFileBytes (argv[1]);
    VggTagger tagger;
    if (! file.parse (bytes.data(), bytes.size()) || ! tagger.load (file)) { std::printf ("modelo inválido\n"); return 1; }
    std::vector<float> l, r;
    double fs = 0;
    if (! readWav (argv[2], l, r, fs)) { std::printf ("WAV inválido\n"); return 1; }
    const double maxSec = argc > 3 ? std::atof (argv[3]) : 20.0;
    if (l.size() > (size_t) (maxSec * fs)) { l.resize ((size_t) (maxSec * fs)); if (! r.empty()) r.resize (l.size()); }

    const auto res = analyze (l, r, fs, tagger);
    if (! res.valid) { std::printf ("ERROR: %s\n", res.error.c_str()); return 2; }
    const auto& c = res.classification;
    std::printf ("Instrumento: %s (confianza %.2f, puntuación %.2f, modelo %.2f)   [%.1f s de audio, análisis %.2f s]\n", instrumentName (c.best), c.confidence, c.bestScore, c.modelStrength, res.durationSec, res.processingSec);
    std::printf ("  planitud %.3f\n", res.spectrum.flatness);
    std::vector<std::pair<double, int>> ranked;
    for (int i = 0; i < kNumInstruments - 1; ++i) ranked.push_back ({ c.probs[(size_t) i], i });
    std::sort (ranked.rbegin(), ranked.rend());
    std::printf ("  Alternativas:");
    for (int i = 0; i < 4; ++i) std::printf ("  %s %.2f", instrumentName ((Instrument) ranked[(size_t) i].second), ranked[(size_t) i].first);
    std::printf ("\n  Etiquetas del modelo:");
    for (auto& t : c.topTags) std::printf (" %s %.2f,", t.first.c_str(), t.second);
    const auto& sp = res.spectrum;
    std::printf ("\n  LUFS %.1f  LRA %.1f  pico %.1f dBFS  cresta %.1f dB  ruido %.0f dBFS  corr %.2f  ancho %.2f\n",
                 res.loudness.integratedLufs, res.loudness.loudnessRange, sp.peakDbfs, sp.crestDb, sp.noiseFloorDbfs, sp.correlation, sp.widthRatio);
    std::printf ("  f0 mediana %.0f Hz (voz %.2f)  percusiv. %.2f  transit. %.2f  aislados %.2f  ataques/s %.2f  variedad %.2f oct\n",
                 res.pitch.medianF0, res.pitch.voicedRatio, sp.percussiveRatio, sp.transientEnergy, sp.isolatedDecayRatio, sp.onsetRate, sp.onsetTimbreSpreadOct);
    std::printf ("  centroide %.0f Hz  inclinación %.1f dB/oct  zonas: graves %+.1f  medios-graves %+.1f  medios %+.1f  presencia %+.1f  sibil. %+.1f  aire %+.1f\n",
                 sp.centroidHz, sp.tiltDbPerOct, sp.devBass, sp.devLowMid, sp.devMid, sp.devPresence, sp.devSibilance, sp.devAir);
    for (const auto& f : res.findings)
        std::printf ("  [%.2f] %s\n", f.severity, f.text.c_str());

    // Fase 3: propuestas A/B/C
    const auto set = generateCandidates (suggestInputFrom (res, c.best));
    std::printf ("  Propuestas (%.2f s, distancia mínima entre curvas %.2f dB):\n", set.processingSec, set.minDistanceDb);
    for (const auto& cand : set.candidates)
    {
        std::printf ("   %s %-18s claridad %.2f natural %.2f equilibrio %.2f transientes %.2f  sonoridad %+.1f dB  ajuste %.2f dB  %d bandas\n",
                     cand.key.c_str(), cand.name.c_str(), cand.scores.clarity, cand.scores.naturalness, cand.scores.balance,
                     cand.scores.transients, cand.loudnessChangeDb, cand.fitRmsDb, cand.numBands);
        std::printf ("      %s\n", cand.description.c_str());
    }
    return 0;
}
