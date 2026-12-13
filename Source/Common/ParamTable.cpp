#include "ParamTable.h"

namespace msp
{
    using namespace juce;

    static NormalisableRange<float> freqRange (float lo, float hi)
    {
        NormalisableRange<float> r (lo, hi);
        r.setSkewForCentre (std::sqrt (lo * hi));
        return r;
    }

    ParamTable::ParamTable()
    {
        auto add = [this] (const String& id, const String& name, NormalisableRange<float> r, float def, Unit u,
                           bool mod, StringArray choices = {})
        {
            ParamSpec s;
            s.id = id; s.name = name; s.range = r; s.def = def; s.unit = u; s.modulatable = mod; s.choices = choices;
            lookup[id.toStdString()] = (int) list.size();
            list.push_back (s);
        };

        for (int b = 0; b < kMaxBands; ++b)
        {
            const String n = "B" + String (b + 1) + " ";
            add (bandId (b, BP::on),       n + "Enabled",   { 0.0f, 1.0f, 1.0f }, 1.0f, Unit::Bool, false);
            add (bandId (b, BP::solo),     n + "Solo",      { 0.0f, 1.0f, 1.0f }, 0.0f, Unit::Bool, false);
            add (bandId (b, BP::mute),     n + "Mute",      { 0.0f, 1.0f, 1.0f }, 0.0f, Unit::Bool, false);
            add (bandId (b, BP::style),    n + "Style",     { 0.0f, (float) (kNumStyles - 1), 1.0f }, (float) kDefaultStyle, Unit::Choice, false, styleNames());
            add (bandId (b, BP::drive),    n + "Drive",     { 0.0f, 100.0f, 0.01f }, 25.0f, Unit::Percent, true);
            add (bandId (b, BP::drivePan), n + "Drive Pan", { -1.0f, 1.0f, 0.001f }, 0.0f, Unit::Pan, true);
            add (bandId (b, BP::mix),      n + "Mix",       { 0.0f, 100.0f, 0.01f }, 100.0f, Unit::Percent, true);
            add (bandId (b, BP::fb),       n + "Feedback",  { 0.0f, 100.0f, 0.01f }, 0.0f, Unit::Percent, true);
            add (bandId (b, BP::fbFreq),   n + "Feedback Freq", freqRange (20.0f, 20000.0f), 1000.0f, Unit::Hz, true);
            add (bandId (b, BP::dyn),      n + "Dynamics",  { -100.0f, 100.0f, 0.01f }, 0.0f, Unit::BipolarPercent, true);
            add (bandId (b, BP::bass),     n + "Bass",      { -12.0f, 12.0f, 0.01f }, 0.0f, Unit::Db, true);
            add (bandId (b, BP::mid),      n + "Mid",       { -12.0f, 12.0f, 0.01f }, 0.0f, Unit::Db, true);
            add (bandId (b, BP::treble),   n + "Treble",    { -12.0f, 12.0f, 0.01f }, 0.0f, Unit::Db, true);
            add (bandId (b, BP::pres),     n + "Presence",  { -12.0f, 12.0f, 0.01f }, 0.0f, Unit::Db, true);
            add (bandId (b, BP::level),    n + "Level",     { -60.0f, 36.0f, 0.01f }, 0.0f, Unit::Db, true);
            add (bandId (b, BP::levelPan), n + "Level Pan", { -1.0f, 1.0f, 0.001f }, 0.0f, Unit::Pan, true);
        }

        for (int x = 0; x < kMaxXovers; ++x)
        {
            add (xoverFreqId (x),  "Crossover " + String (x + 1),       freqRange (20.0f, 20000.0f), kDefaultXover[x], Unit::Hz, true);
            add (xoverSlopeId (x), "Crossover " + String (x + 1) + " Slope", { 0.0f, 3.0f, 1.0f }, 2.0f, Unit::Choice, false, slopeNames());
        }

        add (GP::bands,      "Bands",          { 1.0f, (float) kMaxBands, 1.0f }, 1.0f, Unit::Plain, false);
        add (GP::inGain,     "Input Gain",     { -36.0f, 36.0f, 0.01f }, 0.0f, Unit::Db, true);
        add (GP::inPan,      "Input Pan",      { -1.0f, 1.0f, 0.001f }, 0.0f, Unit::Pan, true);
        add (GP::outGain,    "Output Gain",    { -36.0f, 36.0f, 0.01f }, 0.0f, Unit::Db, true);
        add (GP::outPan,     "Output Pan",     { -1.0f, 1.0f, 0.001f }, 0.0f, Unit::Pan, true);
        add (GP::mix,        "Mix",            { 0.0f, 100.0f, 0.01f }, 100.0f, Unit::Percent, true);
        add (GP::hq,         "High Quality",   { 0.0f, 2.0f, 1.0f }, 0.0f, Unit::Choice, false, hqNames());
        add (GP::linear,     "Linear Phase",   { 0.0f, 1.0f, 1.0f }, 0.0f, Unit::Bool, false);
        add (GP::ms,         "Mid/Side",       { 0.0f, 1.0f, 1.0f }, 0.0f, Unit::Bool, false);
        add (GP::unrestrict, "Unrestricted Feedback", { 0.0f, 1.0f, 1.0f }, 0.0f, Unit::Bool, false);
        add (GP::bypass,     "Bypass",         { 0.0f, 1.0f, 1.0f }, 0.0f, Unit::Bool, false);
        add (GP::cream,      "Cream",          { 0.0f, 100.0f, 0.01f }, 65.0f, Unit::Percent, true);

        for (int p = 0; p < kNumXy; ++p)
        {
            add (xyId (p, false), "XY " + String (p + 1) + " X", { 0.0f, 1.0f, 0.0001f }, 0.5f, Unit::Plain, false);
            add (xyId (p, true),  "XY " + String (p + 1) + " Y", { 0.0f, 1.0f, 0.0001f }, 0.5f, Unit::Plain, false);
        }

        for (int b = 0; b < kMaxBands; ++b)
            for (int k = 0; k < 16; ++k)
                idx.band[b][k] = indexOf (bandId (b, bandParamNames()[k].toRawUTF8()));
        for (int x = 0; x < kMaxXovers; ++x) { idx.xFreq[x] = indexOf (xoverFreqId (x)); idx.xSlope[x] = indexOf (xoverSlopeId (x)); }
        idx.bands = indexOf (GP::bands);   idx.inGain = indexOf (GP::inGain);   idx.inPan = indexOf (GP::inPan);
        idx.outGain = indexOf (GP::outGain); idx.outPan = indexOf (GP::outPan); idx.mix = indexOf (GP::mix);
        idx.hq = indexOf (GP::hq);         idx.linear = indexOf (GP::linear);   idx.ms = indexOf (GP::ms);
        idx.unrestricted = indexOf (GP::unrestrict); idx.bypass = indexOf (GP::bypass); idx.cream = indexOf (GP::cream);
        for (int p = 0; p < kNumXy; ++p) { idx.xy[p][0] = indexOf (xyId (p, false)); idx.xy[p][1] = indexOf (xyId (p, true)); }
    }

    int ParamTable::indexOf (const String& id) const
    {
        auto it = lookup.find (id.toStdString());
        return it == lookup.end() ? -1 : it->second;
    }

    String ParamTable::valueText (int i, float v) const
    {
        const auto& s = list[(size_t) i];
        switch (s.unit)
        {
            case Unit::Percent:        return String (roundToInt (v)) + "%";
            case Unit::BipolarPercent: return (v > 0.5f ? "+" : "") + String (roundToInt (v)) + "%";
            case Unit::Db:             return v <= -59.9f && s.range.start <= -59.9f ? String ("-inf dB") : (v > 0.0f ? "+" : "") + String (v, 1) + " dB";
            case Unit::Hz:             return v >= 1000.0f ? String (v / 1000.0f, v >= 10000.0f ? 1 : 2) + " kHz" : String (roundToInt (v)) + " Hz";
            case Unit::Pan:            return std::abs (v) < 0.005f ? String ("C") : (v < 0 ? "L" : "R") + String (roundToInt (std::abs (v) * 100.0f));
            case Unit::Bool:           return v > 0.5f ? "On" : "Off";
            case Unit::Choice:         return s.choices[jlimit (0, s.choices.size() - 1, roundToInt (v))];
            case Unit::Plain:
            default:                   return String (v, s.range.interval >= 1.0f ? 0 : 2);
        }
    }

    AudioProcessorValueTreeState::ParameterLayout ParamTable::createLayout() const
    {
        AudioProcessorValueTreeState::ParameterLayout layout;
        for (size_t i = 0; i < list.size(); ++i)
        {
            const auto& s = list[i];
            const int index = (int) i;
            if (s.unit == Unit::Bool)
                layout.add (std::make_unique<AudioParameterBool> (ParameterID { s.id, 1 }, s.name, s.def > 0.5f));
            else if (s.unit == Unit::Choice)
                layout.add (std::make_unique<AudioParameterChoice> (ParameterID { s.id, 1 }, s.name, s.choices, roundToInt (s.def)));
            else
                layout.add (std::make_unique<AudioParameterFloat> (ParameterID { s.id, 1 }, s.name, s.range, s.def,
                    AudioParameterFloatAttributes().withStringFromValueFunction ([this, index] (float v, int) { return valueText (index, v); })));
        }
        return layout;
    }
}
