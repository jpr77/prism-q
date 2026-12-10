#include "Parameters.h"

#include <cmath>

namespace prism::params
{
using APF = juce::AudioParameterFloat;
/** Interruptor Off/On. Se usa AudioParameterChoice porque AudioParameterBool de JUCE guarda el valor
    normalizado sin cuantizar (p. ej. 0.51) mientras el estado guardado lo cuantiza: pluginval detecta que
    el valor restaurado difiere del original. Choice cuantiza en setValue, así que ambos coinciden. */
std::unique_ptr<juce::AudioParameterChoice> makeSwitch (const juce::String& id, int version, const juce::String& name, bool def)
{
    return std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { id, version }, name,
                                                         juce::StringArray { "Off", "On" }, def ? 1 : 0);
}
using APC = juce::AudioParameterChoice;

juce::String bandId (int band, const char* field)
{
    return "b" + juce::String (band + 1).paddedLeft ('0', 2) + "_" + field;
}

juce::StringArray filterTypeNames() { return { "Bell", "Low Shelf", "High Shelf", "Low Cut", "High Cut", "Notch", "Band Pass" }; }

juce::StringArray slopeNames()
{
    juce::StringArray s;
    for (int db : kSlopeDbPerOct)
        s.add (juce::String (db) + " dB/oct");
    return s;
}

juce::StringArray placementNames() { return { "Stereo", "Left", "Right", "Mid", "Side" }; }

float defaultBandFreq (int band)
{
    return (float) (30.0 * std::pow (16000.0 / 30.0, band / (double) (kMaxBands - 1)));
}

namespace
{
    juce::NormalisableRange<float> logRange (float lo, float hi)
    {
        return { lo, hi,
                 [] (float a, float b, float v) { return a * std::pow (b / a, v); },
                 [] (float a, float b, float x) { return std::log (x / a) / std::log (b / a); },
                 [] (float, float, float x) { return x; } };
    }

    juce::String freqToText (float hz, int)
    {
        return hz >= 1000.0f ? juce::String (hz / 1000.0f, hz >= 10000.0f ? 1 : 2) + " kHz"
                             : juce::String (hz, hz >= 100.0f ? 0 : 1) + " Hz";
    }
} // namespace

juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    const int v = 1; // versión de parámetro (VST3 / AU hint)

    for (int b = 0; b < kMaxBands; ++b)
    {
        const juce::String n = "Band " + juce::String (b + 1) + " ";
        auto group = std::make_unique<juce::AudioProcessorParameterGroup> ("band" + juce::String (b + 1), n.trim(), "|");
        group->addChild (makeSwitch (bandId (b, "on"), v, n + "On", false));
        group->addChild (std::make_unique<APC> (juce::ParameterID { bandId (b, "type"), v }, n + "Type", filterTypeNames(), 0));
        group->addChild (std::make_unique<APF> (juce::ParameterID { bandId (b, "freq"), v }, n + "Freq",
                                                logRange ((float) kMinFreq, (float) kMaxFreq), defaultBandFreq (b),
                                                juce::AudioParameterFloatAttributes().withStringFromValueFunction (freqToText)
                                                                                     .withLabel ("Hz")));
        group->addChild (std::make_unique<APF> (juce::ParameterID { bandId (b, "gain"), v }, n + "Gain",
                                                juce::NormalisableRange<float> ((float) -kMaxGainDb, (float) kMaxGainDb, 0.01f), 0.0f,
                                                juce::AudioParameterFloatAttributes().withLabel ("dB")));
        group->addChild (std::make_unique<APF> (juce::ParameterID { bandId (b, "q"), v }, n + "Q",
                                                logRange ((float) kMinQ, (float) kMaxQ), 0.7071f,
                                                juce::AudioParameterFloatAttributes().withStringFromValueFunction (
                                                    [] (float x, int) { return juce::String (x, x < 10.0f ? 2 : 1); })));
        group->addChild (std::make_unique<APC> (juce::ParameterID { bandId (b, "slope"), v }, n + "Slope", slopeNames(), 1));
        group->addChild (std::make_unique<APC> (juce::ParameterID { bandId (b, "place"), v }, n + "Placement", placementNames(), 0));
        // Fase 4: "on" indica que la banda existe; "active" permite desactivarla sin perder sus ajustes.
        group->addChild (makeSwitch (bandId (b, "active"), 2, n + "Active", true));
        layout.add (std::move (group));
    }

    layout.add (std::make_unique<APF> (juce::ParameterID { kOutGain, v }, "Output Gain",
                                       juce::NormalisableRange<float> (-24.0f, 24.0f, 0.01f), 0.0f,
                                       juce::AudioParameterFloatAttributes().withLabel ("dB")));
    layout.add (makeSwitch (kAutoGain, v, "Auto Gain", false));
    layout.add (std::make_unique<APC> (juce::ParameterID { kPhaseMode, v }, "Phase Mode",
                                       juce::StringArray { "Minimum Phase", "Linear Phase" }, 0));
    layout.add (std::make_unique<APF> (juce::ParameterID { kIntensity, v }, "Intensity",
                                       juce::NormalisableRange<float> (0.0f, 150.0f, 0.1f), 100.0f,
                                       juce::AudioParameterFloatAttributes().withLabel ("%")));
    layout.add (makeSwitch (kOriginal, v, "Original", false));
    return layout;
}

Snapshotter::Snapshotter (juce::AudioProcessorValueTreeState& s)
{
    for (int b = 0; b < kMaxBands; ++b)
    {
        auto& p = bands[(size_t) b];
        p.on = s.getRawParameterValue (bandId (b, "on"));
        p.type = s.getRawParameterValue (bandId (b, "type"));
        p.freq = s.getRawParameterValue (bandId (b, "freq"));
        p.gain = s.getRawParameterValue (bandId (b, "gain"));
        p.q = s.getRawParameterValue (bandId (b, "q"));
        p.slope = s.getRawParameterValue (bandId (b, "slope"));
        p.place = s.getRawParameterValue (bandId (b, "place"));
        p.active = s.getRawParameterValue (bandId (b, "active"));
        jassert (p.on && p.type && p.freq && p.gain && p.q && p.slope && p.place && p.active);
    }
    outGain = s.getRawParameterValue (kOutGain);
    autoGainOn = s.getRawParameterValue (kAutoGain);
    phase = s.getRawParameterValue (kPhaseMode);
    intensityPct = s.getRawParameterValue (kIntensity);
    originalOn = s.getRawParameterValue (kOriginal);
}

void Snapshotter::readBands (BandArray& out) const noexcept
{
    for (size_t b = 0; b < out.size(); ++b)
    {
        const auto& p = bands[b];
        auto& o = out[b];
        o.enabled = p.on->load() > 0.5f && p.active->load() > 0.5f;
        o.type = (FilterType) juce::jlimit (0, (int) FilterType::Count - 1, (int) p.type->load());
        o.freqHz = p.freq->load();
        o.gainDb = p.gain->load();
        o.q = p.q->load();
        o.slope = juce::jlimit (0, kSlopeCount - 1, (int) p.slope->load());
        o.placement = (Placement) juce::jlimit (0, (int) Placement::Count - 1, (int) p.place->load());
    }
}

void Snapshotter::readAudition (int band, float& freqHz, float& q) const noexcept
{
    const auto& p = bands[(size_t) juce::jlimit (0, kMaxBands - 1, band)];
    freqHz = p.freq->load();
    const auto t = (FilterType) (int) p.type->load();
    // Campanas, notch y paso banda: su propia Q (mín. 0,7 para no escuchar un tono puro).
    // Shelves y cortes: región de ~1,5 oct alrededor de la frecuencia de esquina.
    q = (t == FilterType::Bell || t == FilterType::Notch || t == FilterType::BandPass) ? juce::jlimit (0.7f, 12.0f, p.q->load()) : 0.9f;
}

} // namespace prism::params
