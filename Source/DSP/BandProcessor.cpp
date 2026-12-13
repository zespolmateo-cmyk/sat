#include "BandProcessor.h"

namespace msp
{
    namespace
    {
        inline float dbToGain (float db) noexcept { return std::exp (db * 0.11512925f); }
        // zapas przed rdzeniem: drive 0% = prawie czysto nawet dla głośnego materiału (szczyty -4 dBFS)
        constexpr float kHeadroom = 0.4f;
    }

    void BandProcessor::prepare (double sampleRate, int maxSub)
    {
        fs = sampleRate;
        maxBlock = juce::jmax (1, maxSub);

        using OS = juce::dsp::Oversampling<float>;
        for (int t = 0; t < 2; ++t)
            for (int f = 0; f < 3; ++f)
            {
                osSet[t][f] = std::make_unique<OS> (4, (size_t) kHqFactorLog2[f],
                                                     t == 0 ? OS::filterHalfBandPolyphaseIIR : OS::filterHalfBandFIREquiripple,
                                                     f == 0, true);   // Normal: maks. jakość filtrów; 8x/32x: standard (zapas pasma i tak ogromny)
                osSet[t][f]->initProcessing ((size_t) maxBlock);
            }

        for (auto& c : core) c.prepare (fs * 32.0);
        dcR = (float) std::exp (-6.283185307 * 8.0 / fs);
        work.setSize (4, maxBlock);

        os = nullptr;
        const int h = hq; const bool l = lin;
        hq = -1;
        setMode (juce::jmax (0, h), l);
        curStyle = -1;
        reset();
    }

    void BandProcessor::reset()
    {
        for (int ch = 0; ch < 2; ++ch)
        {
            for (auto& b : pre[ch]) b.reset();
            for (auto& b : post[ch]) b.reset();
            for (auto& b : tone[ch]) b.reset();
            harshDet[ch].reset(); harshEq[ch].reset(); warm[ch].reset();
            core[ch].reset();
        }
        if (os != nullptr) os->reset();
        dryPow = wetPow = 0.0;
        autoGain = 1.0f; envFast = envSlow = 0.0f; dynGain = 1.0f;
        harshEnv = totEnv = 0.0f; silence = 0.0f; fbFade = 1.0f;
        dcX[0] = dcX[1] = dcY[0] = dcY[1] = 0.0f;
        dryActive = true; dryWarm = 1 << 20; dryHold = 0.0f;
    }

    void BandProcessor::setMode (int hqIndex, bool linearPhase)
    {
        hqIndex = juce::jlimit (0, 2, hqIndex);
        if (hqIndex == hq && linearPhase == lin && os != nullptr)
            return;
        hq = hqIndex; lin = linearPhase;
        os = osSet[lin ? 1 : 0][hq].get();
        os->reset();
        const int factor = 1 << kHqFactorLog2[hq];
        for (auto& c : core) { c.setRate (fs * factor, factor); c.reset(); }
    }

    float BandProcessor::getLatency (int hqIndex, bool linearPhase) const
    {
        const auto& o = osSet[linearPhase ? 1 : 0][juce::jlimit (0, 2, hqIndex)];
        return o != nullptr ? o->getLatencyInSamples() : 0.0f;
    }

    void BandProcessor::updateStyleFilters (int style, float cream)
    {
        const auto& d = styleDef (style);
        const bool amp = d.algo == Algo::Amp, tape = d.algo == Algo::Tape;
        double cutoff = juce::jmax (2500.0, (double) d.postLP * (1.0 - 0.35 * cream));
        if (amp) cutoff = juce::jmax (cutoff, (double) d.postLP * 0.85);

        for (int ch = 0; ch < 2; ++ch)
        {
            pre[ch][0].setHighPass (fs, d.preHP, 0.707);
            if (std::abs (d.preLowDb) > 0.01f)  pre[ch][1].setLowShelf (fs, 200.0, 0.7, d.preLowDb);   else pre[ch][1].setIdentity();
            if (std::abs (d.preHighDb) > 0.01f) pre[ch][2].setHighShelf (fs, 2000.0, 0.7, d.preHighDb); else pre[ch][2].setIdentity();
            if (tape) pre[ch][3].setHighShelf (fs, 3000.0, 0.6, 6.0); else pre[ch][3].setIdentity();

            if (amp) post[ch][0].setHighPass (fs, 75.0, 0.707); else post[ch][0].setIdentity();
            if (std::abs (d.postLowDb) > 0.01f)  post[ch][1].setLowShelf (fs, 120.0, 0.7, d.postLowDb);   else post[ch][1].setIdentity();
            if (amp && d.cabPeakDb > 0.01f)       post[ch][2].setPeak (fs, 2300.0, 1.4, d.cabPeakDb);       else post[ch][2].setIdentity();
            if (std::abs (d.postHighDb) > 0.01f) post[ch][3].setHighShelf (fs, 6000.0, 0.7, d.postHighDb); else post[ch][3].setIdentity();
            if (cutoff < fs * 0.45)               post[ch][4].setLowPass (fs, cutoff, 0.6);                else post[ch][4].setIdentity();
            if (tape) post[ch][5].setHighShelf (fs, 3000.0, 0.6, -6.0); else post[ch][5].setIdentity();

            if (cream > 0.01f) warm[ch].setLowShelf (fs, 180.0, 0.7, 1.2 * cream); else warm[ch].setIdentity();
            harshDet[ch].setBandPass (fs, 3500.0, 0.9);
            if (std::abs (curHarshDb) > 0.05f) harshEq[ch].setPeak (fs, 3300.0, 1.1, curHarshDb); else harshEq[ch].setIdentity();
            core[ch].setStyle (style);
        }
        curStyle = style;
        curCream = cream;
    }

    void BandProcessor::updateTone (const BandParams& p)
    {
        const float v[4] = { p.bass, p.mid, p.treble, p.pres };
        bool changed = false;
        for (int k = 0; k < 4; ++k) if (std::abs (v[k] - toneKey[k]) > 0.01f) changed = true;
        if (! changed) return;
        for (int k = 0; k < 4; ++k) toneKey[k] = v[k];

        for (int ch = 0; ch < 2; ++ch)
        {
            if (std::abs (v[0]) > 0.01f) tone[ch][0].setLowShelf (fs, 100.0, 0.7, v[0]);   else tone[ch][0].setIdentity();
            if (std::abs (v[1]) > 0.01f) tone[ch][1].setPeak (fs, 900.0, 0.8, v[1]);       else tone[ch][1].setIdentity();
            if (std::abs (v[2]) > 0.01f) tone[ch][2].setHighShelf (fs, 4500.0, 0.7, v[2]); else tone[ch][2].setIdentity();
            if (std::abs (v[3]) > 0.01f) tone[ch][3].setPeak (fs, 9000.0, 1.0, v[3]);      else tone[ch][3].setIdentity();
        }
    }

    void BandProcessor::process (const float* inL, const float* inR, int n, const BandParams& p,
                                 float* wetL, float* wetR, float* dryL, float* dryR) noexcept
    {
        if (n <= 0 || os == nullptr) return;

        if (p.style != curStyle || std::abs (p.cream01 - curCream) > 0.005f)
            updateStyleFilters (p.style, p.cream01);
        updateTone (p);
        const auto& sd = styleDef (curStyle);

        // ---- drive z panoramą --------------------------------------------------------------
        const float d01 = juce::jlimit (0.0f, 1.0f, p.drive01);
        const float dDb = std::pow (d01, 1.2f) * sd.maxDriveDb;
        const float target[2] = { dbToGain (juce::jmax (0.0f, dDb - 12.0f * p.drivePan)),
                                  dbToGain (juce::jmax (0.0f, dDb + 12.0f * p.drivePan)) };

        // ---- wejście, wykrywanie ciszy (sprzężenie) ------------------------------------
        float peak = 0.0f;
        for (int i = 0; i < n; ++i) peak = juce::jmax (peak, std::abs (inL[i]), std::abs (inR[i]));
        inputPeak = peak;

        if (p.unrestricted) fbFade = 1.0f;
        else
        {
            silence = peak < 1.0e-4f ? silence + (float) n / (float) fs : 0.0f;
            const float t = silence > 0.05f ? 0.0f : 1.0f;
            fbFade += (t - fbFade) * (t < fbFade ? 0.02f : 0.3f);
        }

        for (int ch = 0; ch < 2; ++ch)
        {
            core[ch].setDrive (d01, target[ch]);
            core[ch].setFeedback (p.fb01 * 0.97f * fbFade, p.fbFreq);
        }

        float* w[4] = { work.getWritePointer (0), work.getWritePointer (1), work.getWritePointer (2), work.getWritePointer (3) };
        const float* in[2] = { inL, inR };
        for (int ch = 0; ch < 2; ++ch)
        {
            const float g0 = driveGain[ch], dg = (target[ch] - g0) / (float) n;
            for (int i = 0; i < n; ++i)
            {
                const float x = in[ch][i];
                float v = pre[ch][0].run (x);
                v = pre[ch][1].run (v);
                v = pre[ch][2].run (v);
                v = pre[ch][3].run (v);
                w[ch][i] = v * (g0 + dg * (float) (i + 1)) * kHeadroom;
                w[ch + 2][i] = x;
            }
            driveGain[ch] = target[ch];
        }

        // ---- suchy tor: aktywny tylko gdy potrzebny (oszczędność CPU) --------------------
        if (p.needDry) { dryHold = 1.0f; if (! dryActive) { dryActive = true; dryWarm = 0; } }
        else if (dryActive) { dryHold -= (float) n / (float) fs; if (dryHold <= 0.0f) dryActive = false; }
        const int warmDelay = 64 + 2 * juce::roundToInt (getLatency (hq, lin));
        const float rampLen = (float) (0.012 * fs);
        auto readyAt = [&] (int wpos) { return juce::jlimit (0.0f, 1.0f, (float) (wpos - warmDelay) / rampLen); };

        // ---- nadpróbkowany rdzeń nieliniowy (kanały 2/3 = suchy sygnał, ta sama faza) -------
        juce::dsp::AudioBlock<float> block (work.getArrayOfWritePointers(), dryActive ? 4 : 2, (size_t) n);
        auto up = os->processSamplesUp (block);
        for (int ch = 0; ch < 2; ++ch)
        {
            float* d = up.getChannelPointer ((size_t) ch);
            const int un = (int) up.getNumSamples();
            for (int j = 0; j < un; ++j)
                d[j] = core[ch].process (d[j]);
        }
        os->processSamplesDown (block);

        // ---- post ----------------------------------------------------------------------------
        const float comp[2] = { 1.0f / (kHeadroom * std::pow (driveGain[0], 0.6f)), 1.0f / (kHeadroom * std::pow (driveGain[1], 0.6f)) };
        const float aPow = (float) (1.0 - std::exp (-1.0 / (0.35 * fs)));
        const float aAg  = (float) (1.0 - std::exp (-1.0 / (0.06 * fs)));
        const float aFa  = (float) (1.0 - std::exp (-1.0 / (0.002 * fs)));
        const float aFr  = (float) (1.0 - std::exp (-1.0 / (0.06 * fs)));
        const float aSa  = (float) (1.0 - std::exp (-1.0 / (0.25 * fs)));
        const float aSr  = (float) (1.0 - std::exp (-1.0 / (0.7 * fs)));
        const float aH   = (float) (1.0 - std::exp (-1.0 / (0.03 * fs)));

        const float lg = p.levelDb <= -59.9f ? 0.0f : dbToGain (p.levelDb);
        const float lt[2] = { lg * (p.levelPan > 0.0f ? 1.0f - p.levelPan : 1.0f), lg * (p.levelPan < 0.0f ? 1.0f + p.levelPan : 1.0f) };
        const float k = juce::jlimit (-1.0f, 1.0f, p.dyn * 0.01f);
        float agTarget = autoGain;
        float act = 0.0f;

        for (int i = 0; i < n; ++i)
        {
            float y[2], dv[2];
            for (int ch = 0; ch < 2; ++ch)
            {
                float v = w[ch][i] * comp[ch];
                const float dcIn = v;                                   // bloker DC (asymetria stylów)
                v = v - dcX[ch] + dcR * dcY[ch];
                dcX[ch] = dcIn; dcY[ch] = v;
                for (auto& f : post[ch]) v = f.run (v);
                y[ch] = v;
            }

            // auto-poziom (drive nie zmienia głośności) - odniesienie: wejście pasma
            dryPow += aPow * (0.5 * ((double) inL[i] * inL[i] + (double) inR[i] * inR[i]) - dryPow);
            wetPow += aPow * (0.5 * ((double) y[0] * y[0] + (double) y[1] * y[1]) - wetPow);
            if (dryPow > 1.0e-10 && wetPow > 1.0e-12)
                agTarget = juce::jlimit (0.0625f, 16.0f, (float) std::sqrt (dryPow / wetPow));
            autoGain += aAg * (agTarget - autoGain);

            float hmax = 0.0f, tmax = 0.0f;
            for (int ch = 0; ch < 2; ++ch)
            {
                y[ch] *= autoGain;
                hmax = juce::jmax (hmax, std::abs (harshDet[ch].process (y[ch])));
                tmax = juce::jmax (tmax, std::abs (y[ch]));
                y[ch] = warm[ch].run (harshEq[ch].run (y[ch]));
            }
            harshEnv += aH * (hmax - harshEnv);
            totEnv   += aH * (tmax - totEnv);
            act = juce::jmax (act, tmax);

            // dynamika: > 0 pompująca kompresja, < 0 bramka / ekspansja
            if (std::abs (k) > 0.001f)
            {
                const float e = juce::jmax (std::abs (y[0]), std::abs (y[1]));
                envFast += (e > envFast ? aFa : aFr) * (e - envFast);
                envSlow += (envFast > envSlow ? aSa : aSr) * (envFast - envSlow);
                float g = 1.0f;
                if (envSlow > 1.0e-5f)
                {
                    const float lr = std::log ((envFast + 1.0e-9f) / envSlow);
                    g = k > 0.0f ? juce::jlimit (0.1f, 2.5f, std::exp (-0.9f * k * lr))
                                 : juce::jmin (1.0f, std::exp (2.2f * -k * lr));
                }
                else if (k < 0.0f) g = 0.0f;
                dynGain += 0.2f * (g - dynGain);
            }
            else dynGain = 1.0f;

            const float t = (float) (i + 1) / (float) n;
            const float m = mixPrev + (p.mix01 - mixPrev) * t;
            const float ready = dryActive ? readyAt (dryWarm + i) : 0.0f;
            for (int ch = 0; ch < 2; ++ch)
            {
                float v = y[ch] * dynGain;
                for (auto& f : tone[ch]) v = f.run (v);
                // gdy suchy tor dopiero startuje, płynnie przechodzimy z "100% wet"
                dv[ch] = v + ready * (w[ch + 2][i] - v);
                const float out = dv[ch] + m * (v - dv[ch]);
                const float lgi = levelGain[ch] + (lt[ch] - levelGain[ch]) * t;
                const float wet = out * lgi;
                (ch == 0 ? wetL : wetR)[i] = wet;
                (ch == 0 ? dryL : dryR)[i] = ready >= 1.0f ? w[ch + 2][i] : wet + ready * (w[ch + 2][i] - wet);
            }
        }
        mixPrev = p.mix01;
        if (dryActive && dryWarm < (1 << 20)) dryWarm += n;
        levelGain[0] = lt[0]; levelGain[1] = lt[1];
        activity += 0.2f * (act * d01 - activity);

        // ---- CREAM: dynamiczne wygładzanie ostrych harmonicznych (2.5-5 kHz) ----------------
        const float ratio = harshEnv / (totEnv + 1.0e-9f);
        const float cut = -p.cream01 * 7.0f * juce::jlimit (0.0f, 1.0f, (ratio - 0.28f) / 0.3f);
        if (std::abs (cut - curHarshDb) > 0.25f)
        {
            curHarshDb = cut;
            for (auto& h : harshEq)
                if (std::abs (curHarshDb) > 0.05f) h.setPeak (fs, 3300.0, 1.1, curHarshDb); else h.setIdentity();
        }
    }
}
