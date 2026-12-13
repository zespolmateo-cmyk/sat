#pragma once

#include <juce_core/juce_core.h>
#include <atomic>
#include <array>
#include <vector>

namespace msp
{
    struct AnalysisResult
    {
        float rmsDb         = -100.0f;  // średni RMS (mono)
        float loudRmsDb     = -100.0f;  // RMS głośnych fragmentów (80. percentyl okien 300 ms)
        float peakDb        = -100.0f;  // szczyt próbkowy
        float crestDb       = 0.0f;     // mediana (szczyt - RMS) w oknach
        float lowRatio      = 0.0f;     // udział energii < 150 Hz
        float lowMidRatio   = 0.0f;     // 150 - 800 Hz
        float midRatio      = 0.0f;     // 800 Hz - 4 kHz
        float highRatio     = 0.0f;     // udział energii > 4 kHz
        float airRatio      = 0.0f;     // > 10 kHz
        float onsetsPerSec  = 0.0f;     // gęstość transjentów
        float stereoWidth   = 0.0f;     // S / (M + S)
        float seconds       = 0.0f;

        // nagrany fragment (tylko próbki z sygnałem) - AI symuluje na nim kompresor
        std::vector<float> left, right;
        double sampleRate = 44100.0;
    };

    // Lokalna analiza sygnału dla AI PRESET ASSIST.
    // process() wywoływane w wątku audio, reszta w wątku GUI.
    class AIAnalyzer
    {
    public:
        enum State { idle = 0, requested = 1, running = 2, done = 3 };

        void prepare (double sampleRate);

        void start()  noexcept { state.store (requested); progress.store (0.0f); }
        void cancel() noexcept { state.store (idle);      progress.store (0.0f); }

        bool  isRunning() const noexcept   { const int s = state.load(); return s == requested || s == running; }
        bool  hasResult() const noexcept   { return state.load (std::memory_order_acquire) == done; }
        float getProgress() const noexcept { return progress.load(); }

        // wywoływać w wątku GUI po hasResult() == true
        AnalysisResult takeResult();

        void process (const float* left, const float* right, int numSamples) noexcept;

        static constexpr float kSecondsNeeded = 6.0f;

    private:
        void resetStats() noexcept;
        void finish() noexcept;

        std::atomic<int>   state { idle };
        std::atomic<float> progress { 0.0f };

        double fs = 44100.0;
        AnalysisResult result;

        std::vector<float> capL, capR;   // prealokowane w prepare()
        size_t captureCount = 0;

        // statystyki (tylko wątek audio)
        double sumSq = 0, sideSq = 0, lowSq = 0, highSq = 0, lowMidSq = 0, midSq = 0, airSq = 0;
        double activeSamples = 0;
        float  peak = 0;
        float  lpLow = 0, lpHigh = 0, cLow = 0, cHigh = 0;
        float  lp800 = 0, lp10k = 0, c800 = 0, c10k = 0;
        float  envFast = 0, envSlow = 0, relFast = 0, cSlow = 0;
        int    sinceOnset = 0, onsets = 0;

        double winSq = 0; float winPeak = 0; int winCount = 0, winLength = 0;
        static constexpr int kMaxWindows = 64;
        std::array<float, kMaxWindows> winRms {}, winCrest {};
        int numWindows = 0;
    };
}
