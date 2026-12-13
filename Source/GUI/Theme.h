#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "Common/Params.h"

#ifndef PL
 #define PL(x) juce::String::fromUTF8 (x)
#endif

namespace msp
{
    struct Pal
    {
        static inline const juce::Colour bg        { 0xff141113 };
        static inline const juce::Colour panel     { 0xff1d191c };
        static inline const juce::Colour panel2    { 0xff2a2428 };
        static inline const juce::Colour edge      { 0xff3a3236 };
        static inline const juce::Colour text      { 0xfff1e9e6 };
        static inline const juce::Colour textDim   { 0xffa5979a };
        static inline const juce::Colour textFaint { 0xff6b5f62 };
        static inline const juce::Colour accent    { 0xffff5a36 };   // "żar" saturacji
        static inline const juce::Colour accent2   { 0xffffb347 };
        static inline const juce::Colour cream     { 0xfff3e3c3 };
        static inline const juce::Colour red       { 0xffe0283a };
        static inline const juce::Colour ok        { 0xff62f08a };

        static juce::Colour band (int i)
        {
            static const juce::Colour c[kMaxBands] = { juce::Colour (0xffff5a3c), juce::Colour (0xffffae3c), juce::Colour (0xffe8e04a),
                                                       juce::Colour (0xff47d9a4), juce::Colour (0xff4aa6ff), juce::Colour (0xffb873ff) };
            return c[juce::jlimit (0, kMaxBands - 1, i)];
        }
        static juce::Colour source (int srcType)   // SrcType: 1 LFO, 2 EG, 3 EF, 4 MIDI, 5 XY
        {
            switch (srcType)
            {
                case 1: return juce::Colour (0xff38d4ff);
                case 2: return juce::Colour (0xff6dff8e);
                case 3: return juce::Colour (0xffffa23c);
                case 4: return juce::Colour (0xffff5cc8);
                case 5: return juce::Colour (0xffffe14a);
                default: return juce::Colours::white;
            }
        }
    };

    juce::Font uiFont (float height, bool bold = false);

    void fillAngularMetal (juce::Graphics& g, juce::Point<float> c, float r, float base, float amp, juce::Colour tint = juce::Colours::white);
    void drawMLogo (juce::Graphics& g, juce::Rectangle<float> area, float shine);      // shine 0..1 - animowany odblask
    void drawScrew (juce::Graphics& g, juce::Point<float> c, float r, float angle);
    void drawWoodFrame (juce::Graphics& g, juce::Rectangle<float> outer, float thickness);
    void drawInsetPanel (juce::Graphics& g, juce::Rectangle<float> r, float corner, bool raised = false);
    void drawGlow (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c, float radius);

    // Pokrętło 3D: statyczny korpus z pamięci podręcznej + wskaźnik
    void drawKnob3D (juce::Graphics& g, juce::Point<float> c, float R, float angle, juce::Colour accent, bool hover, bool big = false);

    // pomocnicze
    juce::Point<float> angleDir (float a);
    juce::String formatHz (float f);
}
