#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include "Common/Params.h"

namespace msp
{
    constexpr int kMaxLfo = 8, kMaxEg = 8, kMaxEf = 8, kMaxMidi = 8, kMaxSlots = 50, kMaxSteps = 16;

    enum class SrcType : juce::uint8 { None = 0, Lfo, Eg, Ef, Midi, Xy };

    struct SourceId
    {
        SrcType type = SrcType::None;
        int index = 0;
        bool valid() const noexcept { return type != SrcType::None; }
        bool operator== (const SourceId& o) const noexcept { return type == o.type && index == o.index; }
        juce::String toString() const;
        static SourceId fromString (const juce::String& s);
        juce::String displayName() const;
    };

    enum SrcParam { spLfoFreq = 0, spLfoGlide, spLfoBalance, spLfoPhase, spEgThreshold, spNumSrcParams };

    enum class TgtType : juce::uint8 { None = 0, Param, SrcParam, Slot };

    struct Target
    {
        TgtType type = TgtType::None;
        int index = 0;          // Param: indeks parametru, Slot: numer slotu
        SourceId src;           // SrcParam: źródło
        int srcParam = 0;
        juce::String toString (const class ParamTable& table) const;
        static Target fromString (const juce::String& s, const class ParamTable& table);
    };

    struct Slot
    {
        bool used = false, enabled = true;
        SourceId src;
        Target tgt;
        float amount = 0.5f;   // -1 .. 1
    };

    enum LfoCurve { curveLinear = 0, curveSqr, curveSqrt, curveSine };
    enum MidiTrig { midiOff = 0, midiRetrigger, midiLegato };

    struct LfoCfg
    {
        bool used = false;
        int numSteps = 2;
        float value[kMaxSteps] { 1.0f, -1.0f };
        float glide[kMaxSteps] { 1.0f, 1.0f };
        int   curve[kMaxSteps] { curveSine, curveSine };
        bool  random[kMaxSteps] {};
        bool  sync = false;
        int   syncIndex = 4;        // 16,8,4,2,1,1/2,1/4,1/8,1/16,1/32,1/64 taktu
        float freqHz = 1.0f;
        float offset = 1.0f;        // 0.5 .. 2
        float balance = 0.0f, phase = 0.0f, globalGlide = 0.0f;
        int   midiMode = midiOff;
        bool  snap = false;
    };

    enum Trigger { trigInput = 0, trigSidechain = 1, trigBand0 = 2, trigMidi = 8 };

    struct EgCfg
    {
        bool used = false;
        int trigger = trigInput;
        float thresholdDb = -30.0f;
        float delay = 0.0f, attack = 0.005f, decay = 0.2f, sustain = 0.5f, hold = 0.0f, release = 0.3f;
        float aSlope = 0.0f, dSlope = 0.0f, rSlope = 0.0f;
        bool neutral = false;
    };

    struct EfCfg
    {
        bool used = false;
        int trigger = trigInput;
        float attack = 0.01f, release = 0.15f;
        bool transient = false;
    };

    enum MidiInput { miVelocity = 0, miPitchBend, miModWheel, miAftertouch, miNote, miController };
    enum MidiCurve { mcLinear = 0, mcExp, mcLog, mcSquare, mcSqrt, mcSine };

    struct MidiCfg
    {
        bool used = false;
        int input = miVelocity, cc = 1, curve = mcLinear;
    };

    struct XyCfg
    {
        bool used = false, slider = false, bipolar = true;
    };

    struct ModConfig
    {
        LfoCfg  lfo[kMaxLfo];
        EgCfg   eg[kMaxEg];
        EfCfg   ef[kMaxEf];
        MidiCfg midi[kMaxMidi];
        XyCfg   xy[kNumXy];
        Slot    slots[kMaxSlots];
    };

    struct HostInfo
    {
        double bpm = 120.0, ppq = 0.0;
        bool playing = false;
    };

    // Silnik modulacji - liczony co blok 32 próbek (wątek audio)
    class ModEngine
    {
    public:
        void prepare (double sampleRate, int numParams);
        void reset();
        void setConfig (const ModConfig& c) { cfg = c; }
        const ModConfig& getConfig() const  { return cfg; }

        void handleMidi (const juce::MidiMessage& m);

        // levels: 0 = wejście, 1 = sidechain, 2..7 = pasma (szczyt ostatniego bloku)
        void advance (int numSamples, const float* levels, const HostInfo& host, const float* xyValues);

        // przesunięcia znormalizowanych wartości parametrów (rozmiar = liczba parametrów)
        const std::vector<float>& getParamOffsets() const noexcept { return offsets; }
        const std::vector<juce::uint8>& getParamModulated() const noexcept { return modulated; }

        float getSourceValue (SourceId id) const noexcept;
        float getEgThresholdOffset (int i) const noexcept { return srcOffset[kMaxLfo * 4 + i]; }
        float getLfoPhase (int i) const noexcept { return (float) lfoSt[juce::jlimit (0, kMaxLfo - 1, i)].phase; }
        int   getEgStage (int i) const noexcept  { return egSt[juce::jlimit (0, kMaxEg - 1, i)].stage; }

        static float lfoValueAt (const LfoCfg& c, float phase, const float* randomValues);

    private:
        float evalLfo (int i, int n, const HostInfo& host);
        float evalEg (int i, int n, const float* levels);
        float evalEf (int i, int n, const float* levels);
        float evalMidi (int i) const;

        ModConfig cfg;
        double fs = 48000.0;

        struct LfoState { double phase = 0.0; int lastStep = -1; float randVals[kMaxSteps] {}; float out = 0.0f; };
        struct EgState  { int stage = 0; float t = 0.0f, level = 0.0f, startLevel = 0.0f; bool gate = false; float out = 0.0f; };
        struct EfState  { float env = 0.0f, slow = 0.0f, out = 0.0f; };

        LfoState lfoSt[kMaxLfo];
        EgState  egSt[kMaxEg];
        EfState  efSt[kMaxEf];
        float    xyVal[kNumXy][2] {};
        float    srcOffset[kMaxLfo * 4 + kMaxEg] {};   // modulacja parametrów źródeł
        float    slotAmount[kMaxSlots] {};

        // MIDI
        float velocity = 0.0f, pitchBend = 0.0f, aftertouch = 0.0f, noteNum = 0.0f;
        float cc[128] {};
        int   notesHeld = 0;
        bool  noteOnEvent = false, legatoStart = false;
        juce::uint32 rng = 0xA5A5A5u;

        std::vector<float> offsets;
        std::vector<juce::uint8> modulated;
    };
}
