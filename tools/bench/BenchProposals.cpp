// PRISM Q — Banco de pruebas de las propuestas (Fase 5).
//
//   prism_bench <modelo.pqnn> <carpeta_wav|-> [salida.md]
//   prism_bench kit <modelo.pqnn> <carpeta_wav> <carpeta_salida>
//
// Compara, con las MISMAS entradas de análisis, el generador congelado de la Fase 3 (tools/bench/phase3) con
// el actual, y el actual sin cada mejora (ablación). Todo lo que imprime son medidas objetivas calculadas aquí;
// no hay ninguna evaluación auditiva. El modo "kit" prepara una prueba de escucha a ciegas para personas.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <random>
#include <sstream>
#include <string>
#include <vector>

#include "analysis/AnalysisEngine.h"
#include "analysis/CandidateGenerator.h"
#include "analysis/Loudness.h"
#include "analysis/WavReader.h"
#include "core/FilterEngine.h"
#include "phase3/Phase3CandidateGenerator.h"

using namespace prism;
using namespace prism::analysis;
namespace fs = std::filesystem;

namespace
{
constexpr double kPi = 3.14159265358979323846;

// ------------------------------------------------------------------ señales sintéticas
std::vector<float> pinkNoise (double sec, double fs, double amp, unsigned seed)
{
    std::mt19937 rng (seed);
    std::uniform_real_distribution<double> u (-1.0, 1.0);
    std::vector<float> x ((size_t) (sec * fs));
    double b0 = 0, b1 = 0, b2 = 0, b3 = 0, b4 = 0, b5 = 0, b6 = 0;
    for (auto& v : x)
    {
        const double w = u (rng);
        b0 = 0.99886 * b0 + w * 0.0555179; b1 = 0.99332 * b1 + w * 0.0750759; b2 = 0.96900 * b2 + w * 0.1538520;
        b3 = 0.86650 * b3 + w * 0.3104856; b4 = 0.55000 * b4 + w * 0.5329522; b5 = -0.7616 * b5 - w * 0.0168980;
        v = (float) (amp * (b0 + b1 + b2 + b3 + b4 + b5 + b6 + w * 0.5362) * 0.11);
        b6 = w * 0.115926;
    }
    return x;
}

/** Voz sintética: diente de sierra con vibrato y melodía, filtrada por tres formantes, con frases y pausas. */
std::vector<float> synthVoice (double sec, double fs, unsigned seed)
{
    std::mt19937 rng (seed);
    std::uniform_real_distribution<double> u (-1.0, 1.0);
    std::vector<double> raw ((size_t) (sec * fs));
    const double notes[] { 220.0, 246.9, 261.6, 293.7, 261.6, 246.9, 220.0, 196.0 };
    double phase = 0;
    for (size_t i = 0; i < raw.size(); ++i)
    {
        const double t = (double) i / fs;
        const int note = (int) (t / 0.6) % 8;
        const double inPhrase = std::fmod (t, 2.4) < 2.1 ? 1.0 : 0.0; // pausas para respirar
        const double f0 = notes[note] * (1.0 + 0.008 * std::sin (2 * kPi * 5.5 * t));
        phase += f0 / fs;
        phase -= std::floor (phase);
        // Fuente glotal (diente de sierra) + soplo (ruido) que da contenido real por encima de 5 kHz
        raw[i] = inPhrase * ((2.0 * phase - 1.0) * 0.5 + 0.06 * u (rng));
    }
    BandArray formants {};
    auto bell = [] (double f, double g, double q) { BandParams b; b.enabled = true; b.type = FilterType::Bell; b.freqHz = f; b.gainDb = g; b.q = q; return b; };
    formants[0] = bell (550, 12, 2.5);
    formants[1] = bell (1600, 9, 3.0);
    formants[2] = bell (2700, 8, 3.5);
    formants[3].enabled = true; formants[3].type = FilterType::HighCut; formants[3].freqHz = 14000; formants[3].slope = 0; formants[3].q = 0.7071;
    formants[4].enabled = true; formants[4].type = FilterType::LowCut; formants[4].freqHz = 120; formants[4].slope = 1; formants[4].q = 0.7071;
    FilterEngine e;
    e.prepare (fs);
    e.setBands (formants, 1.0);
    std::vector<double> buf (raw.size() + (size_t) (0.05 * fs), 0.0);
    std::copy (raw.begin(), raw.end(), buf.begin() + (long) (0.05 * fs));
    for (size_t pos = 0; pos < buf.size(); pos += 512)
    {
        const int n = (int) std::min<size_t> (512, buf.size() - pos);
        double* ch[1] = { buf.data() + pos };
        e.process (ch, 1, n);
    }
    std::vector<float> out (raw.size());
    double peak = 1e-9;
    for (size_t i = 0; i < out.size(); ++i) peak = std::max (peak, std::abs (buf[i + (size_t) (0.05 * fs)]));
    for (size_t i = 0; i < out.size(); ++i) out[i] = (float) (0.5 * buf[i + (size_t) (0.05 * fs)] / peak);
    return out;
}

std::vector<float> applyBands (const std::vector<float>& x, double fs, const BandArray& bands, double intensity = 1.0)
{
    FilterEngine e;
    e.prepare (fs);
    e.setBands (bands, intensity);
    // Pre-roll con silencio para completar el fundido de entrada de las bandas
    std::vector<double> pre ((size_t) (0.05 * fs), 0.0);
    double* pc[1] = { pre.data() };
    e.process (pc, 1, (int) pre.size());
    std::vector<double> buf (x.begin(), x.end());
    for (size_t pos = 0; pos < buf.size(); pos += 512)
    {
        double* ch[1] = { buf.data() + pos };
        e.process (ch, 1, (int) std::min<size_t> (512, buf.size() - pos));
    }
    return std::vector<float> (buf.begin(), buf.end());
}

BandParams bandOf (FilterType t, double f, double g, double q)
{
    BandParams b; b.enabled = true; b.type = t; b.freqHz = f; b.gainDb = g; b.q = q; return b;
}

// ------------------------------------------------------------------ métricas
double curveAt (const std::vector<double>& fr, const std::vector<double>& c, double f)
{
    size_t best = 0;
    for (size_t i = 0; i < fr.size(); ++i) if (std::abs (std::log (fr[i] / f)) < std::abs (std::log (fr[best] / f))) best = i;
    return c[best];
}
double meanIn (const std::vector<double>& fr, const std::vector<double>& c, double lo, double hi)
{
    double s = 0; int n = 0;
    for (size_t i = 0; i < fr.size(); ++i) if (fr[i] >= lo && fr[i] <= hi) { s += c[i]; ++n; }
    return n ? s / n : 0.0;
}
double minIn (const std::vector<double>& fr, const std::vector<double>& c, double lo, double hi)
{
    double m = 0;
    for (size_t i = 0; i < fr.size(); ++i) if (fr[i] >= lo && fr[i] <= hi) m = std::min (m, c[i]);
    return m;
}
/** Corrección RMS (dB) ponderada por la energía de la señal, fuera de [lo, hi] ampliado media octava. */
double collateral (const SuggestInput& in, const std::vector<double>& fr, const std::vector<double>& c, double lo, double hi)
{
    double s = 0, w = 0;
    double lmax = -1e9;
    for (double l : in.levelDb) lmax = std::max (lmax, l);
    for (size_t i = 0; i < fr.size(); ++i)
    {
        if (fr[i] >= lo / 1.414 && fr[i] <= hi * 1.414) continue;
        double lv = in.levelDb.front();
        for (size_t j = 1; j < in.freqs.size(); ++j) if (in.freqs[j] >= fr[i]) { lv = in.levelDb[j]; break; }
        const double wi = std::clamp ((lv - (lmax - 50.0)) / 30.0, 0.0, 1.0);
        s += wi * c[i] * c[i]; w += wi;
    }
    return w > 0 ? std::sqrt (s / w) : 0.0;
}

struct Generated
{
    std::string label;
    std::vector<double> freqs;
    std::array<std::vector<double>, 3> curves;
    std::array<BandArray, 3> bands;
    std::array<int, 3> numBands {};
    std::array<std::string, 3> names;
    std::array<std::vector<std::string>, 3> reasons;
    double minDistance = 0, ms = 0;
};

template <typename Set>
Generated collect (const char* label, const Set& s, double ms)
{
    Generated g;
    g.label = label;
    g.freqs = s.freqs;
    g.minDistance = s.minDistanceDb;
    g.ms = ms;
    for (size_t k = 0; k < 3; ++k)
    {
        g.curves[k] = s.candidates[k].curveDb;
        g.bands[k] = s.candidates[k].bands;
        g.numBands[k] = s.candidates[k].numBands;
        g.names[k] = s.candidates[k].name;
        if constexpr (requires { s.candidates[0].reasons; }) g.reasons[k] = s.candidates[k].reasons;
    }
    return g;
}

std::vector<Generated> generateAll (const AnalysisResult& res, Instrument inst, double confidence)
{
    std::vector<Generated> out;
    auto timeIt = [] (auto&& f) { const auto t0 = std::chrono::steady_clock::now(); auto r = f(); return std::make_pair (r, std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t0).count()); };
    {
        auto in3 = phase3::suggestInputFrom (res, inst);
        auto [s, ms] = timeIt ([&] { return phase3::generateCandidates (in3); });
        out.push_back (collect ("Fase 3", s, ms));
    }
    auto in5 = suggestInputFrom (res, inst);
    in5.confidence = confidence;
    {
        auto [s, ms] = timeIt ([&] { return generateCandidates (in5); });
        out.push_back (collect ("Fase 5", s, ms));
    }
    {
        auto in = in5; in.perceptualWeighting = true;
        auto [s, ms] = timeIt ([&] { return generateCandidates (in); });
        out.push_back (collect ("F5 + ponderación perceptiva (ERB)", s, ms));
    }
    {
        auto in = in5; in.responsiveIntentions = false;
        auto [s, ms] = timeIt ([&] { return generateCandidates (in); });
        out.push_back (collect ("F5 sin intenciones adaptativas", s, ms));
    }
    return out;
}

/** Pico (dB) tras igualar la sonoridad de la versión procesada a la del original. */
double peakIncreaseAtEqualLoudness (const std::vector<float>& x, double fs, const BandArray& bands)
{
    const auto y = applyBands (x, fs, bands);
    const double lx = measureLoudness (x, {}, fs).integratedLufs, ly = measureLoudness (y, {}, fs).integratedLufs;
    const double g = std::pow (10.0, (lx - ly) / 20.0);
    double px = 1e-12, py = 1e-12;
    for (size_t i = 0; i < x.size(); ++i) { px = std::max (px, (double) std::abs (x[i])); py = std::max (py, g * std::abs (y[i])); }
    return 20.0 * std::log10 (py / px);
}

std::string fmt (const char* f, double v) { char b[64]; std::snprintf (b, sizeof b, f, v); return b; }

// ------------------------------------------------------------------ WAV de 24 bits
void writeWav24 (const std::string& path, const std::vector<float>& l, const std::vector<float>& r, double fs)
{
    const int ch = r.empty() ? 1 : 2;
    const uint32_t n = (uint32_t) l.size(), dataBytes = n * (uint32_t) ch * 3u;
    std::ofstream o (path, std::ios::binary);
    auto u32 = [&] (uint32_t v) { o.write ((const char*) &v, 4); };
    auto u16 = [&] (uint16_t v) { o.write ((const char*) &v, 2); };
    o.write ("RIFF", 4); u32 (36 + dataBytes); o.write ("WAVE", 4);
    o.write ("fmt ", 4); u32 (16); u16 (1); u16 ((uint16_t) ch); u32 ((uint32_t) fs); u32 ((uint32_t) fs * (uint32_t) ch * 3u); u16 ((uint16_t) (ch * 3)); u16 (24);
    o.write ("data", 4); u32 (dataBytes);
    for (uint32_t i = 0; i < n; ++i)
        for (int c = 0; c < ch; ++c)
        {
            const double v = std::clamp ((double) (c == 0 ? l[i] : r[i]), -1.0, 1.0 - 1.0 / 8388608.0);
            const int32_t s = (int32_t) std::lround (v * 8388608.0);
            const char b[3] { (char) (s & 0xff), (char) ((s >> 8) & 0xff), (char) ((s >> 16) & 0xff) };
            o.write (b, 3);
        }
}
} // namespace

int runKit (const VggTagger& tagger, const std::string& wavDir, const std::string& outDir)
{
    // Prueba de escucha a ciegas: 8 s de cada grabación, original + A/B/C de la Fase 5, todos a −23 LUFS,
    // con nombres barajados. La clave va en un fichero aparte.
    struct Item { const char* file; double start; };
    const Item items[] { { "198-209-0000.wav", 2.0 }, { "5703-47212-0000.wav", 2.0 }, { "Kevin_MacLeod_-_Vibe_Ace.wav", 20.0 },
                         { "admiralbob77_-_Choice_-_Drum-bas.wav", 4.0 }, { "442789__lena-orsa__happy-music-p.wav", 10.0 },
                         { "Hungarian_Dance_number_5_-_Alleg.wav", 4.0 }, { "sorohanro_-_solo-trumpet-06.wav", 0.0 } };
    fs::create_directories (outDir);
    std::ofstream key (outDir + "/CLAVE_no_abrir_hasta_terminar.csv");
    std::ofstream sheet (outDir + "/hoja_de_respuestas.csv");
    key << "item,archivo,version,nombre,bandas\n";
    sheet << "item,archivo,preferencia (1 = la mejor de las 4),comentario\n";
    std::mt19937 rng (20261210);
    int itemNo = 0;
    for (const auto& it : items)
    {
        std::vector<float> l, r;
        double rate = 0;
        if (! readWav (wavDir + "/" + it.file, l, r, rate)) continue;
        const auto res = analyze (std::vector<float> (l.begin(), l.begin() + (long) std::min (l.size(), (size_t) (20 * rate))),
                                  r.empty() ? std::vector<float> {} : std::vector<float> (r.begin(), r.begin() + (long) std::min (r.size(), (size_t) (20 * rate))),
                                  rate, tagger);
        if (! res.valid) continue;
        auto in = suggestInputFrom (res, res.classification.best);
        in.confidence = res.classification.confidence;
        const auto set = generateCandidates (in);
        const size_t s0 = (size_t) (it.start * rate), len = (size_t) (8.0 * rate);
        if (s0 + len > l.size()) continue;
        std::vector<float> xl (l.begin() + (long) s0, l.begin() + (long) (s0 + len)), xr;
        if (! r.empty()) xr.assign (r.begin() + (long) s0, r.begin() + (long) (s0 + len));
        ++itemNo;
        std::vector<int> order { 0, 1, 2, 3 };
        std::shuffle (order.begin(), order.end(), rng);
        for (int v = 0; v < 4; ++v)
        {
            const int version = order[(size_t) v]; // 0 = original, 1..3 = A..C
            std::vector<float> yl = xl, yr = xr;
            if (version > 0)
            {
                yl = applyBands (xl, rate, set.candidates[(size_t) version - 1].bands);
                if (! xr.empty()) yr = applyBands (xr, rate, set.candidates[(size_t) version - 1].bands);
            }
            const double lufs = measureLoudness (yl, yr, rate).integratedLufs;
            const float g = (float) std::pow (10.0, (-23.0 - lufs) / 20.0);
            for (auto& s : yl) s *= g;
            for (auto& s : yr) s *= g;
            char name[64];
            std::snprintf (name, sizeof name, "item%02d_%d.wav", itemNo, v + 1);
            writeWav24 (outDir + "/" + name, yl, yr, rate);
            key << itemNo << "," << name << "," << (version == 0 ? "Original" : std::string (1, (char) ('A' + version - 1))) << ","
                << (version == 0 ? "-" : set.candidates[(size_t) version - 1].name) << "," << (version == 0 ? 0 : set.candidates[(size_t) version - 1].numBands) << "\n";
            sheet << itemNo << "," << name << ",,\n";
        }
        std::printf ("Ítem %d: %s (%s)\n", itemNo, it.file, instrumentName (res.classification.best));
    }
    return 0;
}

int main (int argc, char** argv)
{
    if (argc < 3) { std::printf ("uso: prism_bench modelo.pqnn carpeta_wav [salida.md] | prism_bench kit modelo.pqnn carpeta_wav salida\n"); return 1; }
    const bool kit = std::string (argv[1]) == "kit";
    PqnnFile file;
    auto bytes = readFileBytes (argv[kit ? 2 : 1]);
    VggTagger tagger;
    if (! file.parse (bytes.data(), bytes.size()) || ! tagger.load (file)) { std::printf ("modelo inválido\n"); return 1; }
    if (kit) return argc > 4 ? runKit (tagger, argv[3], argv[4]) : 1;
    const std::string wavDir = argv[2];
    std::ostringstream md;
    const double fs = 48000.0;

    // ================================================================ 1. Problemas sintéticos conocidos
    md << "## 1. Problemas conocidos inyectados en una voz sintética\n\n"
          "Voz sintética (diente de sierra con melodía y vibrato, tres formantes, pausas), analizada como \"Voz femenina\" "
          "(confianza 1). Se inyecta un problema con un filtro conocido y se mide la corrección de cada propuesta en la zona "
          "(dB; negativo = recorta) y la corrección colateral fuera de ella (RMS ponderado por energía, dB).\n\n";
    md << "| Caso | Zona | Algoritmo | A zona / colateral | B zona / colateral | C zona / colateral |\n|---|---|---|---|---|---|\n";
    const auto voice = synthVoice (20.0, fs, 1);
    struct Case { const char* name; BandParams problem; double lo, hi; bool boost; bool useMin; };
    const Case cases[] {
        { "Resonancia +10 dB, Q 12, 1,3 kHz", bandOf (FilterType::Bell, 1300, 10, 12), 1200, 1400, false, true },
        { "Medios graves +6 dB, 400 Hz", bandOf (FilterType::Bell, 400, 6, 1.0), 250, 650, false, false },
        { "Dureza +6 dB, 3,2 kHz", bandOf (FilterType::Bell, 3200, 6, 1.0), 2000, 5000, false, false },
        { "Nasal +6 dB, 1,1 kHz", bandOf (FilterType::Bell, 1100, 6, 1.3), 800, 1500, false, false },
        { "Brillo +6 dB sobre 6 kHz", bandOf (FilterType::HighShelf, 6000, 6, 0.7071), 6000, 10000, false, false },
        { "Apagada −10 dB sobre 3 kHz", bandOf (FilterType::HighShelf, 3000, -10, 0.7071), 2500, 6000, true, false },
    };
    std::map<std::string, std::vector<double>> scoreFix, scoreColl;
    std::vector<std::string> findingsLog;
    for (const auto& cs : cases)
    {
        BandArray pb {};
        pb[0] = cs.problem;
        const auto x = applyBands (voice, fs, pb);
        const auto res = analyze (x, {}, fs, tagger);
        if (! res.valid) { md << "| " << cs.name << " | análisis no válido |||||\n"; continue; }
        const auto gens = generateAll (res, Instrument::FemaleVocal, 1.0);
        const auto in = suggestInputFrom (res, Instrument::FemaleVocal);
        {
            std::string fl;
            for (const auto& fd : detectFindings (res, Instrument::FemaleVocal))
                if (fd.severity >= 0.15) fl += (fl.empty() ? "" : "; ") + fd.text + fmt (" [%.2f]", fd.severity);
            findingsLog.push_back (std::string ("- ") + cs.name + ": " + (fl.empty() ? "ningún hallazgo con severidad ≥ 0,15" : fl)
                                   + fmt (" (zonas: medios graves %+.1f", res.spectrum.devLowMid) + fmt (", medios %+.1f", res.spectrum.devMid)
                                   + fmt (", presencia %+.1f", res.spectrum.devPresence) + fmt (", 5–10 kHz %+.1f dB)", res.spectrum.devSibilance));
        }
        for (const auto& g : gens)
        {
            md << "| " << cs.name << " | " << fmt ("%.0f", cs.lo) << "–" << fmt ("%.0f", cs.hi) << " Hz | " << g.label;
            for (size_t k = 0; k < 3; ++k)
            {
                const double z = cs.useMin ? minIn (g.freqs, g.curves[k], cs.lo, cs.hi) : meanIn (g.freqs, g.curves[k], cs.lo, cs.hi);
                const double coll = collateral (in, g.freqs, g.curves[k], cs.lo, cs.hi);
                md << " | " << fmt ("%+.1f", z) << " / " << fmt ("%.2f", coll);
                // Puntuación de acierto: corrección en la dirección correcta (máx. 6 dB contados)
                scoreFix[g.label].push_back (std::clamp (cs.boost ? z : -z, -6.0, 6.0));
                scoreColl[g.label].push_back (coll);
            }
            md << " |\n";
        }
    }
    md << "\nHallazgos detectados por el análisis en cada caso:\n\n";
    for (const auto& l : findingsLog) md << l << "\n";
    md << "\nResumen (media de los 6 casos × 3 propuestas): corrección en la dirección correcta (mayor es mejor) y corrección "
          "colateral (menor conserva mejor el resto del timbre).\n\n| Algoritmo | Corrección útil (dB) | Colateral (dB) |\n|---|---|---|\n";
    for (const auto& [label, v] : scoreFix)
    {
        double a = 0, b = 0;
        for (double x : v) a += x;
        for (double x : scoreColl[label]) b += x;
        md << "| " << label << " | " << fmt ("%.2f", a / (double) v.size()) << " | " << fmt ("%.2f", b / (double) scoreColl[label].size()) << " |\n";
    }

    // ================================================================ 2. Señales equilibradas: ¿sabe no intervenir?
    md << "\n## 2. Señales sin problemas: corrección innecesaria\n\nCorrección RMS ponderada por energía de cada propuesta (dB). "
          "En A (natural) lo deseable es ≈ 0; B y C aplican su intención.\n\n| Señal | Algoritmo | A | B | C | Distancia mínima entre propuestas |\n|---|---|---|---|---|---|\n";
    std::map<std::string, std::vector<double>> needlessA;
    {
        const std::pair<const char*, std::vector<float>> clean[] { { "Voz sintética sin problemas (voz)", voice },
                                                                   { "Ruido rosa (mezcla)", pinkNoise (20.0, fs, 0.3, 3) } };
        for (const auto& [name, x] : clean)
        {
            const auto res = analyze (x, {}, fs, tagger);
            const Instrument inst = std::string (name).find ("Voz") != std::string::npos ? Instrument::FemaleVocal : Instrument::FullMix;
            const auto in = suggestInputFrom (res, inst);
            for (const auto& g : generateAll (res, inst, 1.0))
            {
                md << "| " << name << " | " << g.label;
                for (size_t k = 0; k < 3; ++k)
                {
                    const double c = collateral (in, g.freqs, g.curves[k], 1e9, 1e9);
                    md << " | " << fmt ("%.2f", c);
                    if (k == 0) needlessA[g.label].push_back (c);
                }
                md << " | " << fmt ("%.2f", g.minDistance) << " |\n";
            }
        }
    }

    // ================================================================ 3. Silencio y nivel bajo
    md << "\n## 3. Silencio y señales de bajo nivel\n\n";
    {
        const auto res = analyze (std::vector<float> ((size_t) (10 * fs), 0.0f), {}, fs, tagger);
        md << "- Silencio (10 s): análisis " << (res.valid ? "válido (inesperado)" : "rechazado") << " — \"" << res.error << "\"\n";
        const auto loud = analyze (pinkNoise (20.0, fs, 0.3, 7), {}, fs, tagger);
        const auto quiet = analyze (pinkNoise (20.0, fs, 0.3 * std::pow (10.0, -30.0 / 20.0), 7), {}, fs, tagger);
        if (loud.valid && quiet.valid)
        {
            auto a = suggestInputFrom (loud, Instrument::FullMix), b = suggestInputFrom (quiet, Instrument::FullMix);
            const auto sa = generateCandidates (a), sb = generateCandidates (b);
            double worst = 0;
            for (size_t k = 0; k < 3; ++k) worst = std::max (worst, curveDistanceDb (a, sa.freqs, sa.candidates[k].curveDb, sb.candidates[k].curveDb));
            md << "- Ruido rosa 30 dB más bajo (≈ −55 dBFS RMS) respecto al mismo ruido: análisis válido; diferencia máxima entre sus propuestas "
               << fmt ("%.2f", worst) << " dB (las propuestas no dependen del nivel absoluto)\n";
        }
        else
            md << "- Ruido rosa 30 dB más bajo: análisis " << (quiet.valid ? "válido" : "rechazado: " + quiet.error) << "\n";
    }

    // ================================================================ 4. Grabaciones reales
    md << "\n## 4. Grabaciones reales (ejemplos de librosa)\n\nInstrumento detectado y su confianza; por algoritmo: "
          "bandas usadas (A/B/C), distancia mínima entre propuestas (dB), pico tras igualar sonoridad (máximo de A/B/C, dB) y "
          "tiempo de generación (ms). Estas grabaciones se usaron para ajustar la Fase 2, así que no son una evaluación "
          "independiente.\n\n| Grabación | Instrumento | Algoritmo | Bandas | Distancia | Pico | ms |\n|---|---|---|---|---|---|---|\n";
    std::map<std::string, std::vector<double>> dist, peaks, times;
    std::vector<std::string> dynLines, dynWhy;
    std::vector<std::string> reasonLines;
    if (wavDir != "-" && fs::exists (wavDir))
    {
        std::vector<fs::path> files;
        for (auto& e : fs::directory_iterator (wavDir)) if (e.path().extension() == ".wav") files.push_back (e.path());
        std::sort (files.begin(), files.end());
        for (const auto& p : files)
        {
            std::vector<float> l, r;
            double rate = 0;
            if (! readWav (p.string(), l, r, rate)) continue;
            const size_t n = std::min (l.size(), (size_t) (20 * rate));
            l.resize (n);
            if (! r.empty()) r.resize (n);
            const auto res = analyze (l, r, rate, tagger);
            if (! res.valid) continue;
            std::vector<float> mono (n);
            for (size_t i = 0; i < n; ++i) mono[i] = r.empty() ? l[i] : 0.5f * (l[i] + r[i]);
            const auto inst = res.classification.best;
            {
                // Fase 6: decisión estática/dinámica con el perfil de nivel real de la grabación
                auto in6 = suggestInputFrom (res, inst);
                in6.confidence = res.classification.confidence;
                in6.levelProfile = res.levelProfile;
                in6.resonances = res.resonances.resonances;
                const auto set6 = generateCandidates (in6);
                std::string counts, why;
                for (size_t k = 0; k < 3; ++k)
                {
                    int nd = 0;
                    for (int b = 0; b < set6.candidates[k].numBands; ++b) nd += set6.candidates[k].bands[(size_t) b].dynamic ? 1 : 0;
                    counts += (k ? "/" : "") + std::to_string (nd);
                    for (const auto& r : set6.candidates[k].reasons)
                        if (r.rfind ("Banda dinámica", 0) == 0) why += std::string ("  - ") + (char) ('A' + k) + ": " + r + "\n";
                }
                dynLines.push_back ("| " + p.stem().string().substr (0, 28) + " | " + instrumentName (inst) + " | " + counts + " |");
                if (! why.empty()) dynWhy.push_back ("- **" + p.stem().string().substr (0, 28) + "**\n" + why);
            }
            for (const auto& g : generateAll (res, inst, res.classification.confidence))
            {
                double pk = -99;
                for (size_t k = 0; k < 3; ++k) pk = std::max (pk, peakIncreaseAtEqualLoudness (mono, rate, g.bands[k]));
                md << "| " << p.stem().string().substr (0, 28) << " | " << instrumentName (inst) << fmt (" %.2f", res.classification.confidence)
                   << " | " << g.label << " | " << g.numBands[0] << "/" << g.numBands[1] << "/" << g.numBands[2] << " | "
                   << fmt ("%.2f", g.minDistance) << " | " << fmt ("%+.1f", pk) << " | " << fmt ("%.0f", g.ms) << " |\n";
                dist[g.label].push_back (g.minDistance);
                peaks[g.label].push_back (pk);
                times[g.label].push_back (g.ms);
                if (g.label == "Fase 5")
                    for (size_t k = 0; k < 3; ++k)
                    {
                        std::string line = "- **" + p.stem().string().substr (0, 28) + " · " + std::string (1, (char) ('A' + k)) + " " + g.names[k] + "**: ";
                        for (size_t i = 0; i < g.reasons[k].size(); ++i) line += (i ? "; " : "") + g.reasons[k][i];
                        reasonLines.push_back (line);
                    }
            }
        }
    }
    md << "\n### Resumen\n\n| Algoritmo | Corrección útil (sint.) | Colateral (sint.) | A en señales limpias | Distancia mín. media (real) | Distancia mín. peor (real) | Pico medio (real) | ms medio |\n|---|---|---|---|---|---|---|---|\n";
    for (const auto& [label, v] : scoreFix)
    {
        auto mean = [] (const std::vector<double>& x) { double s = 0; for (double y : x) s += y; return x.empty() ? 0.0 : s / (double) x.size(); };
        auto minv = [] (const std::vector<double>& x) { return x.empty() ? 0.0 : *std::min_element (x.begin(), x.end()); };
        md << "| " << label << " | " << fmt ("%.2f", mean (v)) << " | " << fmt ("%.2f", mean (scoreColl[label])) << " | "
           << fmt ("%.2f", mean (needlessA[label])) << " | " << fmt ("%.2f", mean (dist[label])) << " | " << fmt ("%.2f", minv (dist[label]))
           << " | " << fmt ("%+.2f", mean (peaks[label])) << " | " << fmt ("%.0f", mean (times[label])) << " |\n";
    }
    md << "\n## 5. Explicaciones generadas (Fase 5, grabaciones reales)\n\n";
    for (const auto& l : reasonLines) md << l << "\n";
    md << "\n## 6. Fase 6: bandas que pasan a dinámicas en grabaciones reales\n\n"
          "Bandas dinámicas por propuesta (A/B/C) cuando el generador recibe el perfil de nivel de la grabación. "
          "Una banda solo se vuelve dinámica si corrige un problema intermitente medido (DSP_SPEC). Las filas de las "
          "secciones anteriores usan las propuestas estáticas para poder compararlas con la Fase 3.\n\n"
          "| Grabación | Instrumento | Dinámicas A/B/C |\n|---|---|---|\n";
    for (const auto& l : dynLines) md << l << "\n";
    md << "\n";
    for (const auto& l : dynWhy) md << l;

    const std::string text = md.str();
    std::printf ("%s", text.c_str());
    if (argc > 3) std::ofstream (argv[3]) << text;
    return 0;
}
