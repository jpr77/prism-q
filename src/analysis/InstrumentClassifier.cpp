#include "InstrumentClassifier.h"

#include <algorithm>
#include <cmath>
#include <map>

namespace prism::analysis
{
namespace
{
    struct Names { const char* name; const char* key; Family family; };
    constexpr Names kNames[] = {
        { "Voz masculina", "male_vocal", Family::Vocal },
        { "Voz femenina", "female_vocal", Family::Vocal },
        { "Coros", "choir", Family::Vocal },
        { "Guitarra acústica", "acoustic_guitar", Family::Guitar },
        { "Guitarra eléctrica", "electric_guitar", Family::Guitar },
        { "Bajo eléctrico", "electric_bass", Family::Bass },
        { "Sub-bass / 808", "sub_808", Family::Bass },
        { "Piano", "piano", Family::Keys },
        { "Teclados", "keys", Family::Keys },
        { "Sintetizador", "synth", Family::Synth },
        { "Pad", "pad", Family::Synth },
        { "Bombo", "kick", Family::Drums },
        { "Caja", "snare", Family::Drums },
        { "Hi-hat", "hihat", Family::Drums },
        { "Toms", "toms", Family::Drums },
        { "Batería completa", "drum_kit", Family::Drums },
        { "Percusión", "percussion", Family::Drums },
        { "Cuerdas", "strings", Family::Orchestral },
        { "Vientos", "winds", Family::Orchestral },
        { "Mezcla completa", "full_mix", Family::Mix },
        { "Desconocido", "unknown", Family::Unknown },
    };
    static_assert (sizeof (kNames) / sizeof (kNames[0]) == (size_t) kNumInstruments);

    double ramp (double x, double a, double b) { return std::clamp ((x - a) / (b - a), 0.0, 1.0); }
    /** Pertenencia trapezoidal suave a [lo, hi] con transición relativa del 25 %. */
    double within (double x, double lo, double hi)
    {
        if (x <= 0) return 0.0;
        return std::min (ramp (x, lo * 0.75, lo), 1.0 - ramp (x, hi, hi * 1.25));
    }
} // namespace

const char* instrumentName (Instrument i) { return kNames[(int) i].name; }
const char* instrumentKey (Instrument i) { return kNames[(int) i].key; }
Family familyOf (Instrument i) { return kNames[(int) i].family; }

Instrument instrumentFromKey (const std::string& key)
{
    for (int i = 0; i < kNumInstruments; ++i)
        if (key == kNames[i].key) return (Instrument) i;
    return Instrument::Unknown;
}

Classification classify (const std::array<float, 50>& tags, const std::vector<std::string>& names,
                         const SpectralProfile& sp, const PitchSummary& pitch)
{
    Classification out;
    std::map<std::string, double> t;
    for (size_t i = 0; i < names.size() && i < tags.size(); ++i)
    {
        t[names[i]] = tags[i];
        out.topTags.emplace_back (names[i], tags[i]);
    }
    std::sort (out.topTags.begin(), out.topTags.end(), [] (auto& a, auto& b) { return a.second > b.second; });
    if (out.topTags.size() > 8) out.topTags.resize (8);
    // Evidencia de etiqueta: mezcla de su valor absoluto y su valor relativo a la etiqueta dominante.
    // Con audio real las probabilidades medias de MTT son bajas (0.1–0.5); lo informativo es qué domina.
    const double topTag = out.topTags.empty() ? 0.0 : std::max (0.05, (double) out.topTags.front().second);
    auto T = [&] (std::initializer_list<const char*> keys)
    {
        double m = 0;
        for (auto* k : keys) if (auto it = t.find (k); it != t.end()) m = std::max (m, it->second);
        return std::clamp (0.6 * m / topTag + 0.4 * std::min (1.0, m / 0.5), 0.0, 1.0) * ramp (m, 0.04, 0.12);
    };

    // ---- Evidencia del modelo (probabilidades medias de etiquetas MTT, 0..1; suelen ser bajas en valor absoluto)
    const double vocal = T ({ "vocal", "vocals", "voice", "singing", "male vocal", "female vocal", "male voice", "female voice", "opera" });
    const double male = T ({ "male", "man", "male vocal", "male voice" });
    const double female = T ({ "female", "woman", "female vocal", "female voice" });
    const double choir = T ({ "choir", "choral" });
    const double guitar = T ({ "guitar" });
    const double piano = T ({ "piano" });
    const double harpsi = T ({ "harpsichord" });
    const double synth = T ({ "synth" });
    const double electronic = T ({ "electronic", "techno", "dance" });
    const double strings = T ({ "strings", "violin", "cello", "harp" });
    const double flute = T ({ "flute" });
    const double drums = T ({ "drums", "beat", "beats" });
    const double rock = T ({ "rock", "metal", "loud" });
    const double soft = T ({ "classical", "classic", "soft", "country", "slow" });
    const double ambient = T ({ "ambient", "new age" });
    const double popular = T ({ "pop", "rock", "dance", "country", "metal" });
    // Voz: el modelo se entrenó con música; en voz hablada las etiquetas de género suelen ser más fuertes que "vocal"
    const double voiceEv = std::min (1.0, std::max (vocal, 1.3 * std::max (male, female)));
    const double tonalTags = std::max ({ vocal, strings, piano, synth, flute, choir, harpsi });

    // ---- Evidencia acústica
    const auto& b = sp.bands;
    const double hpss = ramp (sp.percussiveRatio, 0.35, 0.75);
    const double transient = ramp (sp.transientEnergy, 0.30, 0.60);
    const double P = 0.6 * hpss + 0.4 * transient;               // percusividad general 0..1
    const double Tn = 1.0 - P;
    const double lowShare = b.sub + b.bass;                     // < 250 Hz
    const double highShare = sp.highEnergyRatio;                // > 5 kHz
    const double midShare = b.lowMid + b.mid + b.upperMid;
    const double voiced = pitch.voicedRatio;
    const double f0 = pitch.medianF0;
    const double sustained = ramp (sp.decayMs, 250, 900);
    const double slowAttack = ramp (sp.attackMs, 15, 60);
    const double sparse = 1.0 - ramp (sp.onsetRate, 0.5, 2.5);
    const double variety = ramp (sp.onsetTimbreSpreadOct, 0.9, 1.8);
    const double stereoWide = ramp (sp.widthRatio, 0.05, 0.2); // una fuente única grabada suele ser casi mono
    // Golpes graves que se extinguen antes del siguiente (bombo): HPSS los ve "armónicos" por su cuerpo tonal
    const double lowHits = ramp (sp.isolatedDecayRatio, 0.6, 0.9) * (1.0 - ramp (sp.decayMs, 200, 450)) * ramp (lowShare, 0.6, 0.9);
    const double fullBand = std::min (ramp (lowShare, 0.08, 0.25), ramp (highShare, 0.02, 0.08));
    const double wideSpectrum = ramp (sp.bandwidthHz, 1200, 3000);
    const double monophonic = ramp (voiced, 0.6, 0.9) * (1.0 - ramp (pitch.meanAperiodicity, 0.2, 0.45));
    int groups = 0;
    for (double g : { voiceEv, drums, std::max ({ guitar, piano, synth }), strings }) groups += g > 0.35 ? 1 : 0;
    const double multiSource = groups >= 3 ? 1.0 : groups == 2 ? 0.5 : 0.0;

    std::array<double, kNumInstruments> s {};
    auto at = [&] (Instrument i) -> double& { return s[(size_t) i]; };

    // Pesos heurísticos (no entrenados), calibrados con señales sintéticas y un conjunto pequeño de
    // grabaciones reales (tests/analysis). Cada término está acotado a [0, 1] antes de ponderarse.
    const double maleShare = (male + 0.03) / (male + female + 0.06);
    const double voiceShape = within (sp.centroidHz, 300, 2500) * (1.0 - ramp (lowShare, 0.6, 0.85));
    at (Instrument::MaleVocal) = 6.0 * voiceEv * maleShare + 1.5 * within (f0, 70, 200) * ramp (voiced, 0.2, 0.5) + 1.0 * voiceShape
                                 - 2.5 * drums - 2.0 * P - 2.0 * strings - 1.5;
    at (Instrument::FemaleVocal) = 6.0 * voiceEv * (1.0 - maleShare) + 1.5 * within (f0, 160, 500) * ramp (voiced, 0.2, 0.5) + 1.0 * voiceShape
                                   - 2.5 * drums - 2.0 * P - 2.0 * strings - 1.5;
    at (Instrument::Choir) = 8.0 * choir + 1.0 * vocal * (1.0 - monophonic) - 1.5;
    at (Instrument::AcousticGuitar) = 4.0 * guitar * (1.0 - rock) * (1.0 - drums) + 1.5 * soft * guitar - 2.0 * voiceEv - 2.0 * multiSource - 1.5;
    at (Instrument::ElectricGuitar) = 4.0 * guitar * rock * (1.0 - drums) + 1.0 * ramp (14.0 - sp.crestDb, 0, 6) * Tn * guitar * 3.0 - 2.0 * voiceEv
                                      - 2.0 * multiSource - 1.5;
    const double harmonicsAbove = ramp (b.lowMid + b.mid, 0.02, 0.12);
    const double bassShape = ramp (lowShare, 0.65, 0.9) * (1.0 - ramp (sp.centroidHz, 250, 600));
    at (Instrument::ElectricBass) = 3.5 * bassShape * Tn + 1.5 * within (f0, 35, 250) * ramp (voiced, 0.4, 0.8) + 1.0 * harmonicsAbove
                                    - 3.0 * highShare - 2.0 * voiceEv - 2.0 * multiSource - 2.0 * lowHits - 3.0 * stereoWide - 1.0;
    at (Instrument::SubBass808) = 4.0 * ramp (b.sub + 0.5 * b.bass, 0.5, 0.85) * (1.0 - ramp (sp.centroidHz, 120, 300))
                                  + 1.5 * within (f0, 25, 75) * voiced + 1.5 * sustained - 3.0 * harmonicsAbove - 4.0 * highShare - 1.0;
    at (Instrument::Piano) = 7.0 * piano - 1.0 * drums - 1.0 * voiceEv - 1.0;
    at (Instrument::Keys) = 4.0 * harpsi + 2.5 * piano * electronic + 1.0 * piano * synth - 1.5;
    at (Instrument::Synth) = 4.0 * synth + 2.0 * electronic * Tn * (1.0 - slowAttack) - 1.5 * voiceEv - 1.5 * drums - 1.5;
    at (Instrument::Pad) = 2.5 * synth + 2.5 * ambient + 1.5 * slowAttack + 1.0 * sparse * Tn - 3.0 * P - 1.5 * drums - 1.5;

    // Piezas de batería: exigen percusividad Y ausencia de evidencia tonal del modelo
    const double drumGate = ramp (P, 0.35, 0.6) * (1.0 - ramp (tonalTags, 0.3, 0.7));
    // Caja, hi-hat y percusión son ruidosos y sin tono definido (un silbido o un aullido no lo son)
    const double noisy = ramp (sp.flatness, 0.02, 0.08) * (1.0 - ramp (voiced, 0.35, 0.65));
    const double hits = std::max (drumGate, lowHits);
    at (Instrument::Kick) = 3.0 * hits + 3.0 * ramp (lowShare, 0.5, 0.85) * hits - 4.0 * highShare
                            - 2.0 * variety - 1.5 * sustained - 1.5 * voiceEv - 2.0 * stereoWide - 2.0;
    at (Instrument::Snare) = 4.0 * drumGate * noisy + 1.5 * drums + 1.5 * ramp (b.bass + b.lowMid, 0.05, 0.25) + 1.5 * ramp (midShare + b.presence, 0.35, 0.7)
                             - 3.0 * ramp (b.sub, 0.1, 0.4) - 2.0 * ramp (highShare, 0.5, 0.8) - 2.0 * variety - 2.5;
    at (Instrument::HiHat) = 4.0 * drumGate * noisy + 5.0 * ramp (highShare, 0.35, 0.7) * noisy - 6.0 * ramp (b.bass + b.lowMid, 0.03, 0.15) - 2.0 * variety - 2.5;
    at (Instrument::Toms) = 4.0 * drumGate + 2.0 * ramp (b.bass + b.lowMid, 0.45, 0.8) * (1.0 - ramp (b.sub, 0.2, 0.5)) + 1.0 * ramp (voiced, 0.2, 0.5)
                            - 3.0 * highShare - 2.0 * variety - 3.0;
    at (Instrument::DrumKit) = 3.0 * drumGate + 3.0 * drums + 3.0 * variety * hits + 1.5 * fullBand * P
                               - 3.0 * voiceEv - 1.0 * monophonic - 2.5;
    at (Instrument::Percussion) = 3.0 * drumGate * noisy + 1.0 * ramp (midShare, 0.4, 0.8) + 1.0 * drums * (1.0 - fullBand) - 2.0 * lowShare - 2.5;
    at (Instrument::Strings) = 7.0 * strings - 1.5 * drums - 1.0 * voiceEv - 1.0;
    // Vientos: el modelo MTT solo conoce "flute"; para metales se usa la forma: monofónico, tonal, sin graves, f0 media-aguda
    at (Instrument::Winds) = 6.0 * flute + 4.0 * monophonic * Tn * within (f0, 150, 1200) * (1.0 - ramp (lowShare, 0.15, 0.4))
                             - 2.0 * std::max ({ guitar * 0.5, piano, voiceEv, strings }) - 1.5;
    at (Instrument::FullMix) = 2.5 * multiSource + 2.0 * std::min (voiceEv, drums) * 3.0 + 1.5 * fullBand * wideSpectrum
                               + 1.0 * popular + 2.0 * stereoWide * (1.0 - monophonic) - 2.0 * monophonic - 2.0;
    at (Instrument::Unknown) = -1e9; // no compite en el softmax

    // Softmax con temperatura (más plana = confianza más honesta)
    constexpr double temperature = 0.8;
    double mx = -1e300;
    for (int i = 0; i < kNumInstruments - 1; ++i) mx = std::max (mx, s[(size_t) i]);
    double sum = 0;
    for (int i = 0; i < kNumInstruments - 1; ++i) sum += std::exp ((s[(size_t) i] - mx) / temperature);
    int best = 0;
    for (int i = 0; i < kNumInstruments - 1; ++i)
    {
        out.probs[(size_t) i] = std::exp ((s[(size_t) i] - mx) / temperature) / sum;
        if (out.probs[(size_t) i] > out.probs[(size_t) best]) best = i;
    }
    out.best = (Instrument) best;
    out.bestScore = s[(size_t) best];
    out.modelStrength = out.topTags.empty() ? 0.0 : out.topTags.front().second;
    // Calibración: un clasificador de conjunto cerrado siempre elige algo. Si la evidencia absoluta es débil
    // (puntuación baja o el modelo no reconoce nada con claridad) se reduce la confianza.
    out.confidence = out.probs[(size_t) best] * (0.4 + 0.6 * ramp (out.bestScore, 0.0, 2.0))
                     * (0.6 + 0.4 * ramp (out.modelStrength, 0.10, 0.20));
    if (out.confidence < 0.22 || sp.activeSeconds < 1.0)
        out.best = Instrument::Unknown; // se informa la confianza y las alternativas; el usuario corrige
    return out;
}

} // namespace prism::analysis
