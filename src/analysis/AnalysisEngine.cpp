#include "AnalysisEngine.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdarg>
#include <cstdio>

#include "Resampler.h"

namespace prism::analysis
{
namespace
{
    double ramp (double x, double a, double b) { return std::clamp ((x - a) / (b - a), 0.0, 1.0); }

    std::string fmt (const char* f, ...)
    {
        char buf[256];
        va_list args;
        va_start (args, f);
        std::vsnprintf (buf, sizeof buf, f, args);
        va_end (args);
        return buf;
    }

    std::string hz (double f)
    {
        return f >= 1000.0 ? fmt ("%.1f kHz", f / 1000.0) : fmt ("%.0f Hz", f);
    }
} // namespace

std::vector<Finding> detectFindings (const AnalysisResult& r, Instrument inst)
{
    std::vector<Finding> out;
    const auto& sp = r.spectrum;
    const Family fam = familyOf (inst);
    const bool lowInstrument = fam == Family::Bass || inst == Instrument::Kick || inst == Instrument::Toms;
    const bool drums = fam == Family::Drums;
    auto add = [&] (FindingType t, double sev, double lo, double hi, double v, std::string text)
    {
        if (sev > 0.05) out.push_back ({ t, std::min (1.0, sev), lo, hi, v, std::move (text) });
    };

    // Resonancias
    bool firstLowDrumPeak = true;
    for (const auto& res : r.resonances.resonances)
    {
        double sev = ramp (res.prominenceDb, 5.0, 14.0) * ramp (res.persistence, 0.3, 0.9);
        std::string text = fmt ("Resonancia en %s: +%.1f dB sobre su entorno, Q≈%.0f, presente el %.0f %% del tiempo",
                                hz (res.freqHz).c_str(), res.prominenceDb, res.q, 100.0 * res.persistence);
        if (drums && res.freqHz < 400.0 && firstLowDrumPeak)
        {
            // En tambores, el pico grave persistente suele ser la afinación del parche: es identidad, no defecto.
            firstLowDrumPeak = false;
            sev *= 0.25;
            text = fmt ("Tono propio del tambor en %s (+%.1f dB): probable afinación del parche; se conservará",
                        hz (res.freqHz).c_str(), res.prominenceDb);
        }
        add (FindingType::Resonance, sev, res.freqHz / std::pow (2.0, 0.5 / res.q), res.freqHz * std::pow (2.0, 0.5 / res.q),
             res.prominenceDb, text);
    }

    // Sibilancia (voces y mezclas)
    if (fam == Family::Vocal || fam == Family::Mix)
        add (FindingType::Sibilance, ramp (sp.sibilanceIndexDb, 9.0, 18.0) * (sp.devSibilance > -1.0 ? 1.0 : 0.5),
             5000, 10000, sp.sibilanceIndexDb,
             fmt ("Sibilancia: picos de 5–10 kHz %.1f dB por encima de su nivel típico", sp.sibilanceIndexDb));

    // Balance tonal frente a la inclinación propia de la señal
    if (! lowInstrument && inst != Instrument::HiHat)
        add (FindingType::BassBuildup, ramp (sp.devBass, fam == Family::Mix ? 4.0 : 3.0, 9.0), 60, 250, sp.devBass,
             fmt ("Acumulación de graves: 60–250 Hz %+.1f dB respecto a las bandas vecinas", sp.devBass));
    if (inst != Instrument::HiHat)
        add (FindingType::LowMidExcess, ramp (sp.devLowMid, 2.5, 8.0), 250, 800, sp.devLowMid,
             fmt ("Exceso de medios graves (sonido \"de caja\"): 250–800 Hz %+.1f dB respecto a las bandas vecinas", sp.devLowMid));
    add (FindingType::Harshness, ramp (sp.devPresence, drums ? 5.0 : 3.0, 10.0), 2000, 5000, sp.devPresence,
         fmt ("Dureza: 2–5 kHz %+.1f dB respecto a las bandas vecinas", sp.devPresence));
    if (! lowInstrument && ! drums)
        add (FindingType::LackOfClarity, ramp (-sp.devPresence, 4.0, 10.0), 2000, 5000, sp.devPresence,
             fmt ("Falta de claridad/presencia: 2–5 kHz %+.1f dB respecto a las bandas vecinas", sp.devPresence));
    // Nasal (Fase 5): 800 Hz–2 kHz sobresale de sus vecinas. Solo en voces, guitarra acústica y piano: en
    // vientos, cuerdas, guitarra eléctrica o sintetizadores ese realce suele ser el timbre propio del instrumento.
    if (fam == Family::Vocal || inst == Instrument::AcousticGuitar || inst == Instrument::Piano)
        add (FindingType::Nasal, ramp (sp.devMid, 3.0, 9.0), 800, 2000, sp.devMid,
             fmt ("Sonido nasal: 0,8–2 kHz %+.1f dB respecto a las bandas vecinas", sp.devMid));
    // Exceso de brillo (Fase 5): 5–10 kHz por encima de sus vecinas de forma sostenida (la sibilancia son picos)
    if (inst != Instrument::HiHat && inst != Instrument::Percussion && r.sampleRate >= 24000)
        add (FindingType::Brightness, ramp (sp.devSibilance, 3.5, 10.0) * (fam == Family::Drums ? 0.5 : 1.0), 5000, 10000, sp.devSibilance,
             fmt ("Exceso de brillo: 5–10 kHz %+.1f dB respecto a las bandas vecinas", sp.devSibilance));

    if ((fam == Family::Vocal || fam == Family::Mix || fam == Family::Orchestral || inst == Instrument::AcousticGuitar)
        && r.sampleRate >= 32000)
        add (FindingType::LackOfAir, ramp (-sp.devAir, 6.0, 14.0), 10000, 16000, sp.devAir,
             fmt ("Falta de aire: 10–16 kHz %+.1f dB respecto a las bandas vecinas", sp.devAir));

    // Ruido (solo si hay pausas reales donde medirlo)
    const double pauses = r.durationSec - sp.activeSeconds;
    const double snr = sp.rmsDbfs - sp.noiseFloorDbfs;
    if (pauses >= 0.5 && sp.noiseFloorDbfs > -100.0)
        add (FindingType::Noise, ramp (45.0 - snr, 0.0, 25.0), 0, 0, sp.noiseFloorDbfs,
             fmt ("Ruido de fondo en las pausas ≈ %.0f dBFS (relación señal/ruido ≈ %.0f dB)", sp.noiseFloorDbfs, snr));

    // Dinámica y nivel
    if (sp.peakDbfs >= -0.1)
        add (FindingType::Clipping, 1.0, 0, 0, sp.peakDbfs, fmt ("Picos a %.1f dBFS: posible saturación digital antes del plugin", sp.peakDbfs));
    if (fam != Family::Synth && inst != Instrument::SubBass808 && sp.crestDb < 7.0 && r.loudness.loudnessRange < 3.0)
        add (FindingType::OverCompressed, 0.4 * ramp (7.0 - sp.crestDb, 0, 4), 0, 0, sp.crestDb,
             fmt ("Dinámica muy reducida: factor de cresta %.1f dB, LRA %.1f LU", sp.crestDb, r.loudness.loudnessRange));

    // Estéreo
    if (sp.stereo && sp.widthRatio > 0.02)
    {
        add (FindingType::PhaseIssue, ramp (0.2 - sp.correlation, 0.0, 0.6), 0, 0, sp.correlation,
             fmt ("Correlación estéreo baja (%.2f): riesgo de pérdidas al sumar a mono", sp.correlation));
        if (! sp.bandWidthRatio.empty())
        {
            const double lowSide = std::max (sp.bandWidthRatio[0], sp.bandWidthRatio[1]);
            add (FindingType::NarrowStereo, ramp (lowSide, 0.25, 1.0) * 0.6, 40, 180, lowSide,
                 fmt ("Graves con mucho contenido lateral (Side/Mid = %.2f por debajo de 180 Hz)", lowSide));
        }
    }

    std::sort (out.begin(), out.end(), [] (const Finding& a, const Finding& b) { return a.severity > b.severity; });
    return out;
}

AnalysisResult analyze (const std::vector<float>& left, const std::vector<float>& right, double fs, const VggTagger& tagger)
{
    const auto t0 = std::chrono::steady_clock::now();
    AnalysisResult r;
    r.sampleRate = fs;
    r.durationSec = fs > 0 ? (double) left.size() / fs : 0.0;
    const bool stereo = right.size() == left.size() && ! right.empty();

    std::vector<float> mono (left.size());
    for (size_t i = 0; i < left.size(); ++i)
        mono[i] = stereo ? 0.5f * (left[i] + right[i]) : left[i];

    r.spectrum = analyzeSpectrum (left, stereo ? right : std::vector<float> {}, fs);
    if (r.spectrum.activeSeconds < 1.5)
    {
        r.error = "No hay suficiente señal: se necesitan al menos 2 segundos de audio reproduciéndose.";
        return r;
    }
    r.loudness = measureLoudness (left, stereo ? right : std::vector<float> {}, fs);

    const auto mono16 = resample (mono, fs, (double) VggTagger::kSampleRate);
    r.pitch = trackPitch (mono16);
    r.resonances = detectResonances (mono, fs, r.pitch);

    std::array<float, VggTagger::kNumTags> tags {};
    if (tagger.isLoaded())
        r.taggerPatches = tagger.predict (mono16, tags);
    r.classification = classify (tags, tagger.getLabels(), r.spectrum, r.pitch);
    r.findings = detectFindings (r, r.classification.best);
    r.levelProfile = computeLevelProfile (left, stereo ? right : std::vector<float> {}, fs);
    r.valid = true;
    r.processingSec = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
    return r;
}

} // namespace prism::analysis
