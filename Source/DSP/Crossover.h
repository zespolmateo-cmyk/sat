#pragma once

#include <juce_dsp/juce_dsp.h>
#include "Biquad.h"
#include "Common/Params.h"

namespace msp
{
    // Zwrotnica do 6 pasm. Struktura różnicowa: pasmo_k = LP_k(x) - LP_{k-1}(x),
    // ostatnie = x - LP_{n-1}(x) -> suma pasm zawsze odtwarza sygnał wejściowy.
    // Tryb minimalnofazowy: LP Linkwitz-Riley 6/12/24/48 dB/okt. Tryb liniowy: LP jako FIR (splot).
    class Crossover
    {
    public:
        void prepare (double sampleRate, int maxBlock);
        void reset();

        void setLinearPhase (bool on) noexcept { linear = on; }
        bool isLinearPhase() const noexcept    { return linear; }
        int  getLatency() const noexcept       { return linear ? firLength / 2 : 0; }
        int  getFirLength() const noexcept     { return firLength; }

        // ustawienie FIR dla danej zwrotnicy (wątek GUI / timer - nie audio)
        void loadLinearPhaseFilter (int index, float freq, int slope);
        static void designLowPassFir (std::vector<float>& ir, int length, double fs, float freq, int slope);

        // in: 2 kanały, out: bands[pasmo][kanał] -> wskaźniki na bufory n próbek
        void process (const float* inL, const float* inR, int n, int numBands,
                      const float* freqs, const int* slopes, float* const* bandsL, float* const* bandsR) noexcept;

    private:
        struct LPCascade
        {
            Biquad st[4];
            int numStages = 2;
            float freq = -1.0f; int slope = -1;
            void set (double fs, float f, int s);
            inline float process (float x) noexcept
            {
                for (int i = 0; i < numStages; ++i) x = st[i].process (x);
                return x;
            }
        };

        double fs = 48000.0;
        bool linear = false;
        int firLength = 2048;

        LPCascade lp[kMaxXovers][2];

        juce::dsp::Convolution conv[kMaxXovers] {
            juce::dsp::Convolution { juce::dsp::Convolution::NonUniform { 256 } },
            juce::dsp::Convolution { juce::dsp::Convolution::NonUniform { 256 } },
            juce::dsp::Convolution { juce::dsp::Convolution::NonUniform { 256 } },
            juce::dsp::Convolution { juce::dsp::Convolution::NonUniform { 256 } },
            juce::dsp::Convolution { juce::dsp::Convolution::NonUniform { 256 } } };
        juce::AudioBuffer<float> firBuf[kMaxXovers];
        juce::AudioBuffer<float> delayBuf;
        int delayPos = 0;
    };
}
