#include "StyleCore.h"
#include "FastMath.h"
#include <algorithm>

namespace msp
{
    void StyleCore::prepare (double maxOsRate)
    {
        smBuf.assign ((size_t) (maxOsRate * 0.03) + 8, 0.0f);
        reset();
    }

    void StyleCore::reset()
    {
        for (auto* b : { &fbBP, &ampHP, &ampLP, &lp150, &rectHP, &lp400 })
            b->reset();
        fbState = env = prevIn = crackle = prevLow = envB = held = smNoise = smFb = 0.0f;
        flip = 1.0f;
        holdCount = 0; tubeCount = 0;
        std::fill (smBuf.begin(), smBuf.end(), 0.0f);
        smPos = 0;
    }

    void StyleCore::setRate (double osRate, int factor)
    {
        fs = osRate;
        osFactor = std::max (1, factor);
        ampHP.setHighPass (fs, 140.0, 0.707);
        ampLP.setLowPass (fs, 7500.0, 0.707);
        lp150.setLowPass (fs, 150.0, 0.707);
        rectHP.setHighPass (fs, 12.0, 0.707);
        lp400.setLowPass (fs, 400.0, 0.707);
        envC     = (float) (1.0 - std::exp (-1.0 / (0.012 * fs)));
        smNoiseC = (float) (1.0 - std::exp (-6.283185307 * 2.5 / fs));
        setFeedback (fbGain, 1000.0f);
    }

    void StyleCore::setStyle (int s)
    {
        style = juce::jlimit (0, kNumStyles - 1, s);
        const auto& d = styleDef (style);
        algo = d.algo; bias = d.bias; hard = d.hardness; character = d.character;
        tHardBias = fastTanh (hard * bias);
        tBias     = fastTanh (bias);
        sBias     = bias / std::sqrt (1.0f + bias * bias);
    }

    void StyleCore::setFeedback (float gain, float freqHz)
    {
        fbGain = gain;
        // pasmowo-przepustowy (wzmocnienie 1 w szczycie)
        const double f = std::fmin (std::fmax ((double) freqHz, 20.0), fs * 0.45);
        const double w = 6.283185307179586 * f / fs, c = std::cos (w), al = std::sin (w) / (2.0 * 2.5);
        const double a0 = 1.0 + al;
        fbBP.b0 = al / a0; fbBP.b1 = 0.0; fbBP.b2 = -al / a0; fbBP.a1 = -2.0 * c / a0; fbBP.a2 = (1.0 - al) / a0;
    }

    float StyleCore::process (float x) noexcept
    {
        const float in = x + fbGain * fbState * fbScale;
        float y = 0.0f;

        switch (algo)
        {
            case Algo::Tube:
            {
                env += envC * (std::abs (in) - env);
                if (--tubeCount <= 0)                                               // "sag" - dynamiczna asymetria
                {
                    tubeB  = bias + character * 0.4f * std::min (env, 2.0f);
                    tubeTb = fastTanh (hard * tubeB);
                    tubeCount = 8;
                }
                y = (fastTanh (hard * (in + tubeB)) - tubeTb) / hard;
                if (character > 0.8f)                                               // pęknięta lampa: trzaski
                {
                    if ((rnd (seed) + 1.0f) * 0.5f < 0.0006f * env * env / (float) osFactor)
                        crackle = rnd (seed) * 0.25f * std::min (env, 1.5f);
                    crackle *= 0.996f;
                    y += crackle;
                }
                break;
            }
            case Algo::Tape:
            {
                // nasycenie zależne od zbocza (jak przesterowanie wysokich na taśmie)
                const float slope = (in - prevIn) * (float) osFactor * 0.5f;
                prevIn = in;
                const float s = in + character * 0.35f * slope + bias;
                y = (fastTanh (hard * s) - tHardBias) / hard;
                y = y / (1.0f + 0.15f * character * y * y);
                break;
            }
            case Algo::Saturation:
            {
                const float v = hard * (in + bias);
                y = (v / std::sqrt (1.0f + v * v) - sBias) / hard;
                break;
            }
            case Algo::Transformer:
            {
                const float low = lp150.process (in);
                const float k = hard * 1.6f;
                float v = in - low + fastTanh (low * k) / k;     // rdzeń nasyca się głównie na dole
                v += bias * 0.35f * v * v;                         // parzyste harmoniczne
                y = fastTanh (v * 0.9f) / 0.9f;
                break;
            }
            case Algo::Amp:
            {
                env += envC * (std::abs (in) - env);
                float s1 = fastTanh (in * 1.2f + bias) - tBias;
                s1 = ampLP.process (ampHP.process (s1));
                const float s2 = fastTanh (s1 * (1.0f + 2.2f * hard));
                const float sag = 1.0f / (1.0f + character * 0.3f * env);
                y = fastTanh (s2 * 1.3f * sag) / 1.3f;
                break;
            }
            case Algo::Smudge:
            {
                // rozmazanie: losowo modulowane krótkie opóźnienie z ujemnym sprzężeniem
                const int n = (int) smBuf.size();
                smBuf[(size_t) smPos] = in;
                smNoise += smNoiseC * (rnd (seed) - smNoise);
                const float depth = 0.15f + 0.85f * drive01;
                const float dms = 1.5f + 16.0f * depth * (0.5f + 0.5f * fastTanh (smNoise * 30.0f));
                const float d = std::min ((float) (n - 3), dms * 0.001f * (float) fs);
                float rp = (float) smPos - d;
                while (rp < 0.0f) rp += (float) n;
                const int i0 = (int) rp;
                const float fr = rp - (float) i0;
                const float del = smBuf[(size_t) i0] + fr * (smBuf[(size_t) ((i0 + 1) % n)] - smBuf[(size_t) i0]);
                smPos = (smPos + 1) % n;
                smFb = del;
                y = fastTanh (hard * (0.55f * in + 0.65f * del - 0.2f * smFb)) / hard;
                break;
            }
            case Algo::Breakdown:
            {
                // dzielnik oktawy (sub) + agresywne przesterowanie
                const float low = lp400.process (in);
                if (prevLow <= 0.0f && low > 0.0f) flip = -flip;
                prevLow = low;
                envB += envC * (std::abs (in) - envB);
                const float sub = flip * envB * 1.4f;
                const float v = in * (1.0f - 0.45f * drive01) + sub * (0.4f + 0.8f * drive01);
                y = fastTanh (hard * v) / hard * 1.2f;
                break;
            }
            case Algo::Foldback:
            {
                const float v = in + bias;
                y = triFold (v);   // fałdowanie trójkątne
                break;
            }
            case Algo::Rectify:
            {
                const float amt = 0.35f + 0.6f * drive01;
                float r = (1.0f - amt) * in + amt * std::abs (in);
                r = rectHP.process (r);
                y = fastTanh (hard * r) / hard;
                break;
            }
            case Algo::Destroy:
            {
                const int holdBase = 1 + (int) (drive01 * drive01 * 30.0f);
                if (--holdCount <= 0) { held = in; holdCount = holdBase * osFactor; }
                y = std::round (std::clamp (held, -1.0f, 1.0f) * crushQ) / crushQ;
                break;
            }
            case Algo::Fuzz:
            {
                const float v = in + bias;
                const float a = v > 0.0f ? 1.0f - std::exp (-v * hard) : -(1.0f - std::exp (v * hard * 1.3f)) / 1.3f;
                y = fastTanh (0.8f * a + 0.25f * std::abs (in) * 0.7f);
                break;
            }
        }

        if (! std::isfinite (y)) { reset(); y = 0.0f; }
        if (fbGain > 1.0e-5f)       fbState = fastTanh (fbBP.process (y));
        else if (! juce::exactlyEqual (fbState, 0.0f)) { fbState = 0.0f; fbBP.reset(); }
        return y;
    }
}
