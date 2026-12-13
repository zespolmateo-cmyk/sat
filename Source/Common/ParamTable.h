#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Params.h"

namespace msp
{
    enum class Unit { Percent, Db, Hz, Pan, BipolarPercent, Plain, Bool, Choice };

    struct ParamSpec
    {
        juce::String id, name;
        juce::NormalisableRange<float> range;
        float def = 0.0f;
        Unit unit = Unit::Plain;
        juce::StringArray choices;
        bool modulatable = false;
    };

    // Indeksy parametrów (pozycje w tabeli) - szybki dostęp w silniku
    struct ParamIndex
    {
        int band[kMaxBands][16] {};          // w kolejności bandParamNames()
        int xFreq[kMaxXovers] {}, xSlope[kMaxXovers] {};
        int bands = 0, inGain = 0, inPan = 0, outGain = 0, outPan = 0, mix = 0, hq = 0, linear = 0, ms = 0,
            unrestricted = 0, bypass = 0, cream = 0;
        int xy[kNumXy][2] {};
    };

    enum BandParam { bpOn = 0, bpSolo, bpMute, bpStyle, bpDrive, bpDrivePan, bpMix, bpFb, bpFbFreq, bpDyn,
                     bpBass, bpMid, bpTreble, bpPres, bpLevel, bpLevelPan };

    class ParamTable
    {
    public:
        ParamTable();

        const std::vector<ParamSpec>& specs() const { return list; }
        int size() const { return (int) list.size(); }
        int indexOf (const juce::String& id) const;
        const ParamSpec& operator[] (int i) const { return list[(size_t) i]; }

        float toReal (int i, float norm) const      { return list[(size_t) i].range.convertFrom0to1 (juce::jlimit (0.0f, 1.0f, norm)); }
        float toNorm (int i, float real) const      { return list[(size_t) i].range.convertTo0to1 (list[(size_t) i].range.snapToLegalValue (real)); }
        juce::String valueText (int i, float real) const;

        juce::AudioProcessorValueTreeState::ParameterLayout createLayout() const;

        ParamIndex idx;

        static const ParamTable& get() { static ParamTable t; return t; }

    private:
        std::vector<ParamSpec> list;
        std::unordered_map<std::string, int> lookup;
    };
}
