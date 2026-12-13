#pragma once

#include <juce_dsp/juce_dsp.h>
#include "StyleCore.h"

namespace msp
{
    struct BandParams
    {
        int   style = kDefaultStyle;
        float drive01 = 0.25f, drivePan = 0.0f, mix01 = 1.0f, fb01 = 0.0f, fbFreq = 1000.0f, dyn = 0.0f;
        float bass = 0.0f, mid = 0.0f, treble = 0.0f, pres = 0.0f, levelDb = 0.0f, levelPan = 0.0f;
        float cream01 = 0.65f;
        bool  unrestricted = false;
        bool  needDry = true;      // czy wyrównany suchy sygnał jest potrzebny (mix < 100%, pasmo wyłączone)
    };

    // Jedno pasmo: pre-EQ -> drive -> [nadpróbkowanie: styl + sprzężenie] -> post-EQ + CREAM
    //              -> auto-poziom -> dynamika -> barwa -> mix -> poziom/panorama
    class BandProcessor
    {
    public:
        void prepare (double sampleRate, int maxSub);
        void reset();
        void setMode (int hqIndex, bool linearPhase);
        float getLatency (int hqIndex, bool linearPhase) const;

        // n <= maxSub; wyjście: wet (po poziomie) i dry (wyrównany w czasie)
        void process (const float* inL, const float* inR, int n, const BandParams& p,
                      float* wetL, float* wetR, float* dryL, float* dryR) noexcept;

        float getInputPeak() const noexcept   { return inputPeak; }
        float getDriveActivity() const noexcept { return activity; }   // do animacji

    private:
        void updateStyleFilters (int style, float cream01);
        void updateTone (const BandParams& p);

        double fs = 48000.0;
        int maxBlock = kSubBlock;
        int hq = 0; bool lin = false;
        juce::dsp::Oversampling<float>* os = nullptr;
        std::unique_ptr<juce::dsp::Oversampling<float>> osSet[2][3];
        juce::AudioBuffer<float> work;

        StyleCore core[2];
        Biquad pre[2][4], post[2][6], tone[2][4], harshDet[2], harshEq[2], warm[2];

        int   curStyle = -1;
        float curCream = -1.0f, curHarshDb = 0.0f;
        float toneKey[4] { 99, 99, 99, 99 };
        float driveGain[2] { 1.0f, 1.0f };
        float levelGain[2] { 1.0f, 1.0f };
        float mixPrev = 1.0f;

        double dryPow = 0.0, wetPow = 0.0;
        float autoGain = 1.0f;
        float envFast = 0.0f, envSlow = 0.0f, dynGain = 1.0f;
        float harshEnv = 0.0f, totEnv = 0.0f;
        float silence = 0.0f, fbFade = 1.0f;
        float inputPeak = 0.0f, activity = 0.0f;
        float dcX[2] {}, dcY[2] {}, dcR = 0.999f;
        bool  dryActive = true; int dryWarm = 1 << 20; float dryHold = 0.0f;
    };
}
