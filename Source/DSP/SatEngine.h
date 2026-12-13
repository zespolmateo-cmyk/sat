#pragma once

#include <juce_dsp/juce_dsp.h>
#include "Common/ParamTable.h"
#include "Crossover.h"
#include "BandProcessor.h"
#include "ModEngine.h"

namespace msp
{
    class SatEngine
    {
    public:
        explicit SatEngine (const ParamTable& t);

        void prepare (double sampleRate, int maxBlock);
        void reset();

        // baseNorm: znormalizowane wartości parametrów (bez modulacji)
        void process (float* const* io, int numChannels, int numSamples,
                      const float* const* sidechain, int numScChannels,
                      const juce::MidiBuffer* midi, const HostInfo& host, const float* baseNorm) noexcept;

        int  getLatency (int hq, bool linear) const;
        void setModulationEnabled (bool on) noexcept { modOn = on; }

        ModEngine mod;
        Crossover xover;

        // ---- dane dla GUI ----------------------------------------------------------------
        std::unique_ptr<std::atomic<float>[]> modNorm;      // wartości po modulacji (znormalizowane)
        std::unique_ptr<std::atomic<int>[]>   modBits;      // jakie typy źródeł modulują parametr
        std::atomic<float> srcValue[kMaxLfo + kMaxEg + kMaxEf + kMaxMidi + kNumXy * 2];
        std::atomic<float> bandActivity[kMaxBands];
        std::atomic<float> lfoPhase[kMaxLfo];
        std::atomic<float> meterIn { 0.0f }, meterOut { 0.0f };
        std::atomic<float> xoverEff[kMaxXovers];
        std::atomic<int>   auditionSource { -1 };           // -1 brak, 1 sidechain, 2+k pasmo k

        juce::AbstractFifo analyzerFifo { 16384 };
        std::vector<float> analyzerBuf = std::vector<float> (16384, 0.0f);

        static int srcValueIndex (SourceId id);

    private:
        void processSub (float* const* io, int nCh, int pos, int n, const float* const* sc, int scCh, const float* eff, const float* baseNorm);

        const ParamTable& table;
        double fs = 48000.0;
        BandProcessor bands[kMaxBands];

        juce::AudioBuffer<float> bandBuf, wetBuf, dryBuf, bypassDelay;
        int bypassPos = 0, bypassLen = 1;
        std::vector<float> eff;

        int curHq = 0; bool curLinear = false, modeInit = false;
        int pendingHq = 0, pendingBands = 1, curBands = 1; bool pendingLinear = false;
    public:
        int getActiveBands() const noexcept { return curBands; }
    private:
        float modeFade = 1.0f; int modeState = 0;     // 0 = normalnie, 1 = wyciszanie, 2 = narastanie
        float bypassFade = 0.0f;
        float inG[2] { 1, 1 }, outG[2] { 1, 1 }, mixPrev = 1.0f;
        float onFade[kMaxBands] { 1, 1, 1, 1, 1, 1 }, audFade[kMaxBands] { 1, 1, 1, 1, 1, 1 };
        bool modOn = true;
    };
}
