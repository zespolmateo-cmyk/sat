#include "AIAnalyzer.h"
#include <algorithm>
#include <cmath>

namespace msp
{
    static float toDb (double powerOrLinear, bool isPower)
    {
        const double v = std::max (powerOrLinear, 1.0e-12);
        return (float) (isPower ? 10.0 * std::log10 (v) : 20.0 * std::log10 (v));
    }

    void AIAnalyzer::prepare (double sampleRate)
    {
        fs = sampleRate > 0 ? sampleRate : 44100.0;
        const double twoPi = 6.283185307179586;
        cLow    = (float) (1.0 - std::exp (-twoPi * 150.0  / fs));
        cHigh   = (float) (1.0 - std::exp (-twoPi * 4000.0 / fs));
        c800    = (float) (1.0 - std::exp (-twoPi * 800.0 / fs));
        c10k    = (float) (1.0 - std::exp (-twoPi * std::min (10000.0, fs * 0.4) / fs));
        relFast = (float) std::exp (-1.0 / (0.010 * fs));
        cSlow   = (float) (1.0 - std::exp (-1.0 / (0.200 * fs)));
        winLength = (int) (0.3 * fs);

        const size_t capacity = (size_t) (kSecondsNeeded * fs) + 64;
        capL.assign (capacity, 0.0f);
        capR.assign (capacity, 0.0f);
        resetStats();
    }

    AnalysisResult AIAnalyzer::takeResult()
    {
        AnalysisResult r = result;
        const size_t n = std::min (captureCount, capL.size());
        r.left .assign (capL.begin(), capL.begin() + (std::ptrdiff_t) n);
        r.right.assign (capR.begin(), capR.begin() + (std::ptrdiff_t) n);
        r.sampleRate = fs;
        state.store (idle);
        return r;
    }

    void AIAnalyzer::resetStats() noexcept
    {
        sumSq = sideSq = lowSq = highSq = lowMidSq = midSq = airSq = 0.0;
        lp800 = lp10k = 0.0f;
        activeSamples = 0.0;
        peak = 0.0f;
        lpLow = lpHigh = 0.0f;
        envFast = envSlow = 0.0f;
        sinceOnset = 1 << 20;
        onsets = 0;
        winSq = 0.0; winPeak = 0.0f; winCount = 0;
        numWindows = 0;
        captureCount = 0;
        progress.store (0.0f);
    }

    void AIAnalyzer::process (const float* left, const float* right, int numSamples) noexcept
    {
        int s = state.load();
        if (s == requested)
        {
            resetStats();
            int expected = requested;
            if (! state.compare_exchange_strong (expected, running))
                return;
            s = running;
        }

        if (s != running || left == nullptr)
            return;

        if (right == nullptr)
            right = left;

        const double needed = kSecondsNeeded * fs;
        const int refractory = (int) (0.08 * fs);

        for (int i = 0; i < numSamples; ++i)
        {
            const float l = left[i], r = right[i];
            const float m = 0.5f * (l + r);
            const float sd = 0.5f * (l - r);
            const float a = std::max (std::abs (l), std::abs (r));

            // cisza (< -70 dBFS) nie jest liczona - można włączyć AI przed odtwarzaniem
            if (a < 3.0e-4f)
                continue;

            activeSamples += 1.0;
            if (captureCount < capL.size())
            {
                capL[captureCount] = l;
                capR[captureCount] = r;
                ++captureCount;
            }
            sumSq  += (double) m * m;
            sideSq += (double) sd * sd;
            peak = std::max (peak, a);

            lpLow  += cLow  * (m - lpLow);
            lp800  += c800  * (m - lp800);
            lpHigh += cHigh * (m - lpHigh);
            lp10k  += c10k  * (m - lp10k);
            const float hi = m - lpHigh;
            const float lm = lp800 - lpLow;
            const float md = lpHigh - lp800;
            const float ai = m - lp10k;
            lowSq    += (double) lpLow * lpLow;
            lowMidSq += (double) lm * lm;
            midSq    += (double) md * md;
            highSq   += (double) hi * hi;
            airSq    += (double) ai * ai;

            // transjenty
            const float am = std::abs (m);
            envFast = std::max (am, envFast * relFast);
            envSlow += cSlow * (am - envSlow);
            ++sinceOnset;
            if (envFast > 2.5f * envSlow + 1.0e-4f && envFast > 0.003f && sinceOnset > refractory)
            {
                ++onsets;
                sinceOnset = 0;
            }

            // okna 300 ms
            winSq += (double) a * a;
            winPeak = std::max (winPeak, a);
            if (++winCount >= winLength)
            {
                if (numWindows < kMaxWindows)
                {
                    const float rmsDb = toDb (winSq / winCount, true);
                    winRms[(size_t) numWindows]   = rmsDb;
                    winCrest[(size_t) numWindows] = toDb (winPeak, false) - rmsDb;
                    ++numWindows;
                }
                winSq = 0.0; winPeak = 0.0f; winCount = 0;
            }

            if (activeSamples >= needed)
            {
                finish();
                return;
            }
        }

        progress.store ((float) std::min (1.0, activeSamples / needed));
    }

    void AIAnalyzer::finish() noexcept
    {
        AnalysisResult r;
        const double n = std::max (1.0, activeSamples);

        r.rmsDb   = toDb (sumSq / n, true);
        r.peakDb  = toDb (peak, false);
        r.seconds = (float) (activeSamples / fs);

        const double total = std::max (sumSq, 1.0e-12);
        r.lowRatio    = (float) std::min (1.0, lowSq  / total);
        r.highRatio   = (float) std::min (1.0, highSq / total);
        r.lowMidRatio = (float) std::min (1.0, lowMidSq / total);
        r.midRatio    = (float) std::min (1.0, midSq / total);
        r.airRatio    = (float) std::min (1.0, airSq / total);
        r.stereoWidth = (float) (sideSq / std::max (sumSq + sideSq, 1.0e-12));
        r.onsetsPerSec = (float) (onsets / std::max (0.1, (double) r.seconds));

        if (numWindows > 0)
        {
            std::array<float, kMaxWindows> rms = winRms, crest = winCrest;
            std::sort (rms.begin(),   rms.begin()   + numWindows);
            std::sort (crest.begin(), crest.begin() + numWindows);
            r.loudRmsDb = rms[(size_t) std::min (numWindows - 1, (int) std::floor (numWindows * 0.8))];
            r.crestDb   = crest[(size_t) (numWindows / 2)];
        }
        else
        {
            r.loudRmsDb = r.rmsDb;
            r.crestDb   = r.peakDb - r.rmsDb;
        }

        result = r;
        progress.store (1.0f);

        int expected = running;
        state.compare_exchange_strong (expected, done, std::memory_order_release);
    }
}
