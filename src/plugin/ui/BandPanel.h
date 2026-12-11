// PRISM Q — Panel de la banda seleccionada (modo Advanced).
#pragma once

#include "../PluginProcessor.h"
#include "Theme.h"

namespace prism
{
class BandPanel final : public juce::Component, private juce::Timer
{
public:
    explicit BandPanel (PrismQAudioProcessor& p);
    ~BandPanel() override;

    void setBand (int band);
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;

    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    using CA = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using BA = juce::AudioProcessorValueTreeState::ButtonAttachment;

    PrismQAudioProcessor& processor;
    juce::AudioProcessorValueTreeState& state;
    int band = -1;
    bool lastModified = false;

    juce::TextButton onButton { "ACTIVA" }, lockButton { "BLOQUEAR" }, soloButton { "SOLO" }, restoreButton { "RESTAURAR" },
        deleteButton { "ELIMINAR" }, dynButton;
    /** Desplegable que avisa cuando el usuario lo abre (para abrir la transacción de deshacer). */
    struct EditCombo final : juce::ComboBox
    {
        std::function<void()> onPopupOpened;
        void showPopup() override { if (onPopupOpened) onPopupOpened(); juce::ComboBox::showPopup(); }
    };
    EditCombo type, slope, place;
    /** Slider que abre una transacción de deshacer cuando el usuario escribe un valor en la caja de texto
        (getValueFromText solo se llama en ese caso; los cambios que llegan del gráfico o del host no). */
    struct EditSlider final : juce::Slider
    {
        std::function<void()> onTextEdit;
        double getValueFromText (const juce::String& t) override { if (onTextEdit) onTextEdit(); return juce::Slider::getValueFromText (t); }
    };
    EditSlider freq, gain, q;
    EditSlider thr, range, ratio, att, rel; // Fase 6: EQ dinámico
    void transactionOnEdit (EditSlider& s, const juce::String& what);
    juce::Label freqLabel, gainLabel, qLabel, typeLabel, slopeLabel, placeLabel;
    juce::Label thrLabel, rangeLabel, ratioLabel, attLabel, relLabel;
    bool dynShown = false;
    std::array<EditSlider*, 5> dynSliders() { return { &thr, &range, &ratio, &att, &rel }; }
    std::array<juce::Label*, 5> dynLabels() { return { &thrLabel, &rangeLabel, &ratioLabel, &attLabel, &relLabel }; }

    std::unique_ptr<BA> onAtt, dynAtt;
    std::unique_ptr<CA> typeAtt, slopeAtt, placeAtt;
    std::unique_ptr<SA> freqAtt, gainAtt, qAtt;
    std::array<std::unique_ptr<SA>, 5> dynAtts;
};
} // namespace prism
