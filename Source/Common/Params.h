#pragma once

#include <juce_core/juce_core.h>

#define PL(text) juce::String::fromUTF8 (text)

// Mateo Saturation Pro - stałe, parametry, style
namespace msp
{
    constexpr int kMaxBands = 6;
    constexpr int kMaxXovers = kMaxBands - 1;
    constexpr int kSubBlock = 32;          // modulacja i wygładzanie co 32 próbki

    // ---- style nasycenia ---------------------------------------------------------
    enum class Algo { Tube, Tape, Saturation, Transformer, Amp, Smudge, Breakdown, Foldback, Rectify, Destroy, Fuzz };

    struct StyleDef
    {
        const char* category;
        const char* name;
        Algo  algo;
        float maxDriveDb;   // wzmocnienie przy Drive 100%
        float bias;         // asymetria (parzyste harmoniczne)
        float hardness;     // twardość ograniczania
        float preHP;        // filtr przed nasyceniem (Hz)
        float preLowDb;     // półka 200 Hz przed nasyceniem
        float preHighDb;    // półka 2 kHz przed nasyceniem
        float postLP;       // "kremowy" dolnoprzepustowy po nasyceniu
        float postLowDb;    // półka 120 Hz po nasyceniu
        float postHighDb;   // półka 6 kHz po nasyceniu
        float character;    // parametr zależny od algorytmu
        float cabPeakDb;    // rezonans kolumny (wzmacniacze)
    };

    constexpr int kNumStyles = 28;

    inline const StyleDef& styleDef (int i)
    {
        static const StyleDef s[kNumStyles] = {
            //  category      name                    algo              drive  bias  hard  preHP  preLo preHi postLP  postLo postHi char  cab
            { "Tube",        "Subtle Tube",          Algo::Tube,        18.f, 0.15f, 1.0f,  10.f,  0.f,  0.f, 20000.f, 0.0f,  0.0f, 0.2f, 0.f },
            { "Tube",        "Clean Tube",           Algo::Tube,        24.f, 0.20f, 1.2f,  10.f,  0.f,  0.f, 18000.f, 0.5f,  0.0f, 0.3f, 0.f },
            { "Tube",        "Warm Tube",            Algo::Tube,        30.f, 0.30f, 1.3f,  15.f,  0.f, -1.f, 14000.f, 1.0f, -0.5f, 0.4f, 0.f },
            { "Tube",        "Creamy Tube",          Algo::Tube,        30.f, 0.25f, 1.1f,  15.f,  0.f, -1.f, 11000.f, 1.5f, -1.5f, 0.5f, 0.f },
            { "Tube",        "Broken Tube",          Algo::Tube,        42.f, 0.50f, 2.0f,  30.f,  0.f,  1.f,  9000.f, 0.5f, -1.0f, 1.0f, 0.f },
            { "Tape",        "Subtle Tape",          Algo::Tape,        18.f, 0.05f, 1.0f,  10.f,  0.f,  0.f, 19000.f, 0.5f,  0.0f, 0.2f, 0.f },
            { "Tape",        "Clean Tape",           Algo::Tape,        24.f, 0.05f, 1.2f,  12.f,  0.f,  0.f, 16000.f, 1.0f, -0.5f, 0.3f, 0.f },
            { "Tape",        "Warm Tape",            Algo::Tape,        30.f, 0.08f, 1.4f,  15.f,  0.f,  0.f, 12000.f, 1.5f, -1.0f, 0.4f, 0.f },
            { "Tape",        "Extreme Tape",         Algo::Tape,        42.f, 0.10f, 2.2f,  20.f,  0.f,  1.f,  9000.f, 1.5f, -1.5f, 0.6f, 0.f },
            { "Saturation",  "Subtle Saturation",    Algo::Saturation,  18.f, 0.00f, 1.0f,  10.f,  0.f,  0.f, 20000.f, 0.0f,  0.0f, 0.0f, 0.f },
            { "Saturation",  "Gentle Saturation",    Algo::Saturation,  26.f, 0.02f, 1.4f,  10.f,  0.f,  0.f, 15000.f, 0.5f, -0.5f, 0.0f, 0.f },
            { "Saturation",  "Heavy Saturation",     Algo::Saturation,  40.f, 0.05f, 2.5f,  20.f,  0.f,  0.f, 10000.f, 0.5f, -1.0f, 0.0f, 0.f },
            { "Transformer", "Subtle Transformer",   Algo::Transformer, 18.f, 0.10f, 1.0f,  10.f,  0.f,  0.f, 20000.f, 0.5f,  0.0f, 0.3f, 0.f },
            { "Transformer", "Gentle Transformer",   Algo::Transformer, 24.f, 0.15f, 1.2f,  10.f,  0.f,  0.f, 16000.f, 1.0f, -0.5f, 0.5f, 0.f },
            { "Transformer", "Warm Transformer",     Algo::Transformer, 30.f, 0.20f, 1.5f,  10.f,  0.f, -1.f, 12000.f, 1.5f, -1.0f, 0.7f, 0.f },
            { "Amp",         "US Clean Amp",         Algo::Amp,         30.f, 0.10f, 1.5f,  80.f, -2.f,  2.f,  6500.f, 0.0f,  0.0f, 0.3f, 2.f },
            { "Amp",         "US Crunch Amp",        Algo::Amp,         42.f, 0.15f, 2.5f, 100.f, -3.f,  2.f,  5500.f, 0.5f,  0.0f, 0.5f, 3.f },
            { "Amp",         "UK Crunch Amp",        Algo::Amp,         44.f, 0.25f, 2.8f, 120.f, -3.f,  4.f,  5000.f, 0.0f,  0.5f, 0.6f, 4.f },
            { "Amp",         "UK Lead Amp",          Algo::Amp,         52.f, 0.20f, 3.5f, 150.f, -4.f,  3.f,  4800.f, 0.5f,  0.0f, 0.8f, 4.f },
            { "Amp",         "Smooth Amp",           Algo::Amp,         40.f, 0.10f, 2.0f,  90.f, -2.f,  0.f,  4200.f, 1.0f, -2.0f, 0.5f, 2.f },
            { "Amp",         "Crunchy Amp",          Algo::Amp,         46.f, 0.30f, 3.0f, 110.f, -3.f,  3.f,  5200.f, 0.5f,  0.0f, 0.7f, 3.f },
            { "Amp",         "Screaming Amp",        Algo::Amp,         60.f, 0.20f, 4.5f, 160.f, -5.f,  5.f,  4500.f, 0.0f,  0.0f, 1.0f, 5.f },
            { "FX",          "Smudge",               Algo::Smudge,      24.f, 0.05f, 1.5f,  20.f,  0.f,  0.f, 12000.f, 0.5f, -1.0f, 1.0f, 0.f },
            { "FX",          "Breakdown",            Algo::Breakdown,   40.f, 0.10f, 3.0f,  30.f,  0.f,  0.f,  8000.f, 1.0f, -1.0f, 1.0f, 0.f },
            { "FX",          "Foldback",             Algo::Foldback,    36.f, 0.00f, 1.0f,  20.f,  0.f,  0.f, 11000.f, 0.0f, -1.0f, 1.0f, 0.f },
            { "FX",          "Rectify",              Algo::Rectify,     30.f, 0.00f, 1.5f,  20.f,  0.f,  0.f, 12000.f, 0.0f, -1.0f, 1.0f, 0.f },
            { "FX",          "Destroy",              Algo::Destroy,     30.f, 0.00f, 1.0f,  20.f,  0.f,  0.f, 10000.f, 0.0f, -1.0f, 1.0f, 0.f },
            { "FX",          "Cream Fuzz",           Algo::Fuzz,        48.f, 0.30f, 2.5f,  60.f, -2.f,  0.f,  7000.f, 1.0f, -1.5f, 0.6f, 0.f },
        };
        return s[juce::jlimit (0, kNumStyles - 1, i)];
    }

    inline juce::StringArray styleNames()
    {
        juce::StringArray a;
        for (int i = 0; i < kNumStyles; ++i) a.add (styleDef (i).name);
        return a;
    }

    inline juce::StringArray styleCategories() { return { "Tube", "Tape", "Saturation", "Transformer", "Amp", "FX" }; }

    constexpr int kDefaultStyle = 7;   // Warm Tape

    // ---- identyfikatory parametrów ---------------------------------------------------
    namespace BP   // parametry pasma: "b{n}_" + nazwa
    {
        inline constexpr const char* on       = "on";
        inline constexpr const char* solo     = "solo";
        inline constexpr const char* mute     = "mute";
        inline constexpr const char* style    = "style";
        inline constexpr const char* drive    = "drive";
        inline constexpr const char* drivePan = "dpan";
        inline constexpr const char* mix      = "mix";
        inline constexpr const char* fb       = "fb";
        inline constexpr const char* fbFreq   = "fbfreq";
        inline constexpr const char* dyn      = "dyn";
        inline constexpr const char* bass     = "bass";
        inline constexpr const char* mid      = "mid";
        inline constexpr const char* treble   = "treble";
        inline constexpr const char* pres     = "pres";
        inline constexpr const char* level    = "level";
        inline constexpr const char* levelPan = "lpan";
    }

    inline const juce::StringArray& bandParamNames()
    {
        static const juce::StringArray names { BP::on, BP::solo, BP::mute, BP::style, BP::drive, BP::drivePan, BP::mix, BP::fb,
                                               BP::fbFreq, BP::dyn, BP::bass, BP::mid, BP::treble, BP::pres, BP::level, BP::levelPan };
        return names;
    }

    inline juce::String bandId (int band, const char* name) { return "b" + juce::String (band + 1) + "_" + name; }   // band 0..5
    inline juce::String xoverFreqId (int x)  { return "x" + juce::String (x + 1) + "_freq"; }                        // x 0..4
    inline juce::String xoverSlopeId (int x) { return "x" + juce::String (x + 1) + "_slope"; }
    inline juce::String xyId (int pad, bool y) { return "xy" + juce::String (pad + 1) + (y ? "_y" : "_x"); }

    namespace GP
    {
        inline constexpr const char* bands       = "bands";
        inline constexpr const char* inGain      = "in_gain";
        inline constexpr const char* inPan       = "in_pan";
        inline constexpr const char* outGain     = "out_gain";
        inline constexpr const char* outPan      = "out_pan";
        inline constexpr const char* mix         = "mix";
        inline constexpr const char* hq          = "hq";
        inline constexpr const char* linear      = "linear";
        inline constexpr const char* ms          = "ms";
        inline constexpr const char* unrestrict  = "unrestricted";
        inline constexpr const char* bypass      = "bypass";
        inline constexpr const char* cream       = "cream";
    }

    inline juce::StringArray slopeNames() { return { "6 dB/oct", "12 dB/oct", "24 dB/oct", "48 dB/oct" }; }
    inline juce::StringArray hqNames()    { return { "Normal", "Good (8x)", "Superb (32x)" }; }
    constexpr int kHqFactorLog2[] = { 1, 3, 5 };   // 2x, 8x, 32x

    constexpr float kDefaultXover[kMaxXovers] = { 120.0f, 500.0f, 1500.0f, 4000.0f, 9000.0f };
    constexpr int   kNumXy = 6;
}
