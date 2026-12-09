// PRISM Q — Paleta e identidad visual.
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace prism::theme
{
inline const juce::Colour background { 0xff0a0c11 };
inline const juce::Colour panel { 0xff12151c };
inline const juce::Colour panelRaised { 0xff1a1e27 };
inline const juce::Colour outline { 0xff262b36 };
inline const juce::Colour grid { 0xff1c212b };
inline const juce::Colour gridStrong { 0xff2a303c };
inline const juce::Colour text { 0xffe6e9ef };
inline const juce::Colour textDim { 0xff8a92a3 };
inline const juce::Colour textFaint { 0xff586072 };

inline const juce::Colour turquoise { 0xff2de2d0 };
inline const juce::Colour blue { 0xff3d7bff };
inline const juce::Colour violet { 0xff9b6bff };
inline const juce::Colour warning { 0xffff5a6e };

/** Color de cada banda: recorrido turquesa → azul → violeta. */
inline juce::Colour bandColour (int band, int numBands = 24)
{
    const float t = numBands > 1 ? (float) band / (float) (numBands - 1) : 0.0f;
    return t < 0.5f ? turquoise.interpolatedWith (blue, t * 2.0f)
                    : blue.interpolatedWith (violet, (t - 0.5f) * 2.0f);
}

inline juce::ColourGradient horizontalGradient (juce::Rectangle<float> r, float alpha = 1.0f)
{
    juce::ColourGradient g (turquoise.withAlpha (alpha), r.getX(), 0.0f, violet.withAlpha (alpha), r.getRight(), 0.0f, false);
    g.addColour (0.5, blue.withAlpha (alpha));
    return g;
}

/** Texto de interfaz en UTF-8 (los literales del código fuente están en UTF-8). */
inline juce::String ui (const char* utf8) { return juce::String::fromUTF8 (utf8); }

inline juce::Font font (float height, bool bold = false)
{
    return juce::Font (juce::FontOptions (height, bold ? juce::Font::bold : juce::Font::plain));
}
} // namespace prism::theme
