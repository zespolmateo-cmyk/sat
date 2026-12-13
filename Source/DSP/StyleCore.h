#pragma once

#include <vector>
#include <cmath>
#include "Biquad.h"
#include "Common/Params.h"

namespace msp
{
    // Nieliniowy rdzeń stylu - pracuje w domenie nadpróbkowanej (2x / 8x / 32x)
    class StyleCore
    {
    public:
        void prepare (double maxOsRate);
        void reset();
        void setRate (double osRate, int osFactor);
        void setStyle (int styleIndex);
        void setDrive (float d01, float gainLin) noexcept
        {
            drive01 = d01; fbScale = std::sqrt (std::max (1.0f, gainLin));
            crushQ = std::exp2 (15.0f - 13.0f * d01);
        }
        void setFeedback (float gain, float freqHz);

        float process (float x) noexcept;

    private:
        static inline float rnd (unsigned& s) noexcept
        {
            s ^= s << 13; s ^= s >> 17; s ^= s << 5;
            return (float) s * (2.0f / 4294967295.0f) - 1.0f;
        }

        double fs = 96000.0;
        int    osFactor = 2;
        int    style = kDefaultStyle;
        Algo   algo = Algo::Tape;
        float  bias = 0.0f, hard = 1.0f, character = 0.0f, drive01 = 0.25f;
        float  tHardBias = 0.0f, tBias = 0.0f, sBias = 0.0f, crushQ = 4096.0f;

        Biquad fbBP, ampHP, ampLP, lp150, rectHP, lp400;
        float  fbGain = 0.0f, fbState = 0.0f, fbScale = 1.0f;
        float  env = 0.0f, envC = 0.001f, prevIn = 0.0f, crackle = 0.0f;
        float  flip = 1.0f, prevLow = 0.0f, envB = 0.0f;
        int    holdCount = 0, tubeCount = 0;
        float  tubeB = 0.0f, tubeTb = 0.0f;
        float  held = 0.0f;
        unsigned seed = 0x1234567u;

        // Smudge: modulowana linia opóźniająca
        std::vector<float> smBuf;
        int   smPos = 0;
        float smNoise = 0.0f, smNoiseC = 0.0001f, smFb = 0.0f;
    };
}
