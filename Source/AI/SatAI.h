#pragma once

#include "AIAnalyzer.h"
#include "Common/ParamTable.h"
#include <map>

namespace msp
{
    // AI SATURATION ASSIST
    // 1) analiza widma/dynamiki nagranego fragmentu, 2) dobór pasm, zwrotnic, stylów i barwy,
    // 3) symulacja silnika na nagraniu i bisekcja drive do docelowej ilości harmonicznych.
    class SatAI
    {
    public:
        enum Target { leadVocal = 0, backingVocals, drums, bass, mixBus, mastering, guitarsKeys, synths, numTargets };
        enum Character { cream = 0, warm, punchy, aggressive, lofi, numCharacters };

        static juce::StringArray targetNames();
        static juce::StringArray characterNames();

        struct Suggestion
        {
            std::map<juce::String, float> values;     // id -> wartość rzeczywista
            juce::String name, explanation;
            float harmonicsDb = -100.0f, targetDb = -100.0f;
            int numBands = 1;
        };

        static Suggestion suggest (const AnalysisResult& r, int target, int character,
                                   std::atomic<float>* progress = nullptr);

        // względna energia dodanych harmonicznych (dB) dla podanych ustawień - używane też w testach
        static float measureHarmonics (const AnalysisResult& r, const std::map<juce::String, float>& values);
    };
}
