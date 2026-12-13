#include "SatEngine.h"

namespace msp
{
    namespace
    {
        inline float dbToGain (float db) noexcept { return std::exp (db * 0.11512925f); }
        inline float creamClip (float x) noexcept
        {
            const float a = std::abs (x);
            if (a < 0.9f) return x;
            return (x < 0.0f ? -1.0f : 1.0f) * (0.9f + 0.1f * std::tanh ((a - 0.9f) * 10.0f));
        }
    }

    SatEngine::SatEngine (const ParamTable& t) : table (t)
    {
        const int np = table.size();
        modNorm.reset (new std::atomic<float>[(size_t) np]);
        modBits.reset (new std::atomic<int>[(size_t) np]);
        for (int i = 0; i < np; ++i) { modNorm[(size_t) i].store (0.0f); modBits[(size_t) i].store (0); }
        for (auto& v : srcValue) v.store (0.0f);
        for (auto& v : bandActivity) v.store (0.0f);
        for (auto& v : lfoPhase) v.store (0.0f);
        for (int x = 0; x < kMaxXovers; ++x) xoverEff[x].store (kDefaultXover[x]);
        eff.assign ((size_t) np, 0.0f);
    }

    int SatEngine::srcValueIndex (SourceId id)
    {
        switch (id.type)
        {
            case SrcType::Lfo:  return id.index;
            case SrcType::Eg:   return kMaxLfo + id.index;
            case SrcType::Ef:   return kMaxLfo + kMaxEg + id.index;
            case SrcType::Midi: return kMaxLfo + kMaxEg + kMaxEf + id.index;
            case SrcType::Xy:   return kMaxLfo + kMaxEg + kMaxEf + kMaxMidi + id.index;
            case SrcType::None:
            default:            return -1;
        }
    }

    void SatEngine::prepare (double sampleRate, int maxBlock)
    {
        fs = sampleRate;
        mod.prepare (fs, table.size());
        xover.prepare (fs, kSubBlock);
        for (auto& b : bands) b.prepare (fs, kSubBlock);

        bandBuf.setSize (kMaxBands * 2, kSubBlock);
        wetBuf.setSize (kMaxBands * 2, kSubBlock);
        dryBuf.setSize (kMaxBands * 2, kSubBlock);

        float maxLat = 0.0f;
        for (int h = 0; h < 3; ++h) maxLat = juce::jmax (maxLat, bands[0].getLatency (h, true), bands[0].getLatency (h, false));
        bypassLen = xover.getFirLength() / 2 + (int) std::ceil (maxLat) + 16;
        bypassDelay.setSize (2, bypassLen + 1);
        juce::ignoreUnused (maxBlock);
        modeInit = false;
        reset();
    }

    void SatEngine::reset()
    {
        mod.reset();
        xover.reset();
        for (auto& b : bands) b.reset();
        bypassDelay.clear();
        bypassPos = 0;
    }

    int SatEngine::getLatency (int hq, bool linear) const
    {
        const int cross = linear ? xover.getFirLength() / 2 : 0;
        return cross + juce::roundToInt (bands[0].getLatency (hq, linear));
    }

    void SatEngine::process (float* const* io, int numChannels, int numSamples, const float* const* sc, int scCh,
                             const juce::MidiBuffer* midi, const HostInfo& host, const float* baseNorm) noexcept
    {
        juce::ScopedNoDenormals noDenormals;
        const auto& ix = table.idx;
        const int np = table.size();

        // ---- zmiana trybu HQ / Linear Phase (wyciszenie -> przełączenie -> narastanie) ----------
        const int wantHq = juce::roundToInt (table.toReal (ix.hq, baseNorm[ix.hq]));
        const bool wantLin = baseNorm[ix.linear] > 0.5f;
        const int wantBands = juce::jlimit (1, kMaxBands, juce::roundToInt (table.toReal (ix.bands, baseNorm[ix.bands])));
        if (! modeInit)
        {
            curHq = wantHq; curLinear = wantLin; curBands = wantBands; modeInit = true;
            for (auto& b : bands) b.setMode (curHq, curLinear);
            xover.setLinearPhase (curLinear);
        }
        else if ((wantHq != curHq || wantLin != curLinear || wantBands != curBands) && modeState == 0)
        {
            pendingHq = wantHq; pendingLinear = wantLin; pendingBands = wantBands; modeState = 1;
        }

        int pos = 0;
        while (pos < numSamples)
        {
            const int n = juce::jmin (kSubBlock, numSamples - pos);

            // MIDI w tym fragmencie
            if (midi != nullptr && ! midi->isEmpty())
                for (auto it = midi->findNextSamplePosition (pos); it != midi->cend(); ++it)
                {
                    const auto meta = *it;
                    if (meta.samplePosition >= pos + n) break;
                    mod.handleMidi (meta.getMessage());
                }

            // poziomy wyzwalaczy: wejście, sidechain, pasma
            float levels[8] {};
            for (int ch = 0; ch < juce::jmin (2, numChannels); ++ch)
                for (int i = 0; i < n; ++i) levels[0] = juce::jmax (levels[0], std::abs (io[ch][pos + i]));
            for (int ch = 0; ch < juce::jmin (2, scCh); ++ch)
                if (sc != nullptr && sc[ch] != nullptr)
                    for (int i = 0; i < n; ++i) levels[1] = juce::jmax (levels[1], std::abs (sc[ch][pos + i]));
            for (int b = 0; b < kMaxBands; ++b) levels[2 + b] = bands[b].getInputPeak();

            float xy[kNumXy * 2];
            for (int p = 0; p < kNumXy; ++p) { xy[p * 2] = baseNorm[ix.xy[p][0]]; xy[p * 2 + 1] = baseNorm[ix.xy[p][1]]; }

            if (modOn) mod.advance (n, levels, host, xy);
            const auto& off = mod.getParamOffsets();
            for (int p = 0; p < np; ++p)
                eff[(size_t) p] = table[p].modulatable && modOn ? juce::jlimit (0.0f, 1.0f, baseNorm[p] + off[(size_t) p]) : baseNorm[p];

            processSub (io, numChannels, pos, n, sc, scCh, eff.data(), baseNorm);
            pos += n;
        }

        // ---- publikacja dla GUI --------------------------------------------------------------
        const auto& bits = mod.getParamModulated();
        for (int p = 0; p < np; ++p)
        {
            modNorm[(size_t) p].store (eff[(size_t) p], std::memory_order_relaxed);
            modBits[(size_t) p].store (bits[(size_t) p], std::memory_order_relaxed);
        }
        const auto& cfg = mod.getConfig();
        for (int i = 0; i < kMaxLfo; ++i)  if (cfg.lfo[i].used)  { srcValue[i].store (mod.getSourceValue ({ SrcType::Lfo, i })); lfoPhase[i].store (mod.getLfoPhase (i)); }
        for (int i = 0; i < kMaxEg; ++i)   if (cfg.eg[i].used)   srcValue[kMaxLfo + i].store (mod.getSourceValue ({ SrcType::Eg, i }));
        for (int i = 0; i < kMaxEf; ++i)   if (cfg.ef[i].used)   srcValue[kMaxLfo + kMaxEg + i].store (mod.getSourceValue ({ SrcType::Ef, i }));
        for (int i = 0; i < kMaxMidi; ++i) if (cfg.midi[i].used) srcValue[kMaxLfo + kMaxEg + kMaxEf + i].store (mod.getSourceValue ({ SrcType::Midi, i }));
        for (int i = 0; i < kNumXy * 2; ++i) srcValue[kMaxLfo + kMaxEg + kMaxEf + kMaxMidi + i].store (mod.getSourceValue ({ SrcType::Xy, i }));
        for (int b = 0; b < kMaxBands; ++b) bandActivity[b].store (bands[b].getDriveActivity());
    }

    void SatEngine::processSub (float* const* io, int nCh, int pos, int n, const float* const* sc, int scCh, const float* e, const float* baseNorm)
    {
        const auto& ix = table.idx;
        auto R = [&] (int i) { return table.toReal (i, e[i]); };

        const int numBands = curBands;
        const bool ms = baseNorm[ix.ms] > 0.5f;
        const bool unrestricted = baseNorm[ix.unrestricted] > 0.5f;
        const bool bypass = baseNorm[ix.bypass] > 0.5f;
        const float cream = R (ix.cream) * 0.01f;
        const float mix = R (ix.mix) * 0.01f;

        // ---- wejście ------------------------------------------------------------------------
        const float ig = dbToGain (R (ix.inGain)), ip = R (ix.inPan);
        const float inT[2] = { ig * (ip > 0.0f ? 1.0f - ip : 1.0f), ig * (ip < 0.0f ? 1.0f + ip : 1.0f) };
        const float og = dbToGain (R (ix.outGain)), opn = R (ix.outPan);
        const float outT[2] = { og * (opn > 0.0f ? 1.0f - opn : 1.0f), og * (opn < 0.0f ? 1.0f + opn : 1.0f) };

        float in[2][kSubBlock], raw[2][kSubBlock];
        for (int i = 0; i < n; ++i)
        {
            const float t = (float) (i + 1) / (float) n;
            float l = io[0][pos + i];
            float r = nCh > 1 ? io[1][pos + i] : l;
            raw[0][i] = l; raw[1][i] = r;
            l *= inG[0] + (inT[0] - inG[0]) * t;
            r *= inG[1] + (inT[1] - inG[1]) * t;
            if (ms) { const float m = 0.5f * (l + r), s = 0.5f * (l - r); l = m; r = s; }
            in[0][i] = l; in[1][i] = r;
        }
        inG[0] = inT[0]; inG[1] = inT[1];

        // ---- zwrotnica -------------------------------------------------------------------------
        float freqs[kMaxXovers]; int slopes[kMaxXovers];
        float prev = 10.0f;
        for (int x = 0; x < kMaxXovers; ++x)
        {
            float f = juce::jlimit (20.0f, (float) (fs * 0.45), R (ix.xFreq[x]));
            if (x < numBands - 1) { f = juce::jmax (f, prev * 1.12f); prev = f; }
            freqs[x] = f;
            slopes[x] = juce::roundToInt (table.toReal (ix.xSlope[x], baseNorm[ix.xSlope[x]]));
            xoverEff[x].store (f, std::memory_order_relaxed);
        }

        float* bl[kMaxBands]; float* br[kMaxBands];
        for (int b = 0; b < kMaxBands; ++b) { bl[b] = bandBuf.getWritePointer (b * 2); br[b] = bandBuf.getWritePointer (b * 2 + 1); }
        xover.process (in[0], in[1], n, numBands, freqs, slopes, bl, br);

        // ---- pasma ---------------------------------------------------------------------------------
        const float fadeStep = 1.0f / (float) (0.008 * fs);
        for (int b = numBands; b < kMaxBands; ++b) { onFade[b] = baseNorm[ix.band[b][bpOn]] > 0.5f ? 1.0f : 0.0f; audFade[b] = 1.0f; }
        bool anySolo = false;
        for (int b = 0; b < numBands; ++b) anySolo |= baseNorm[ix.band[b][bpSolo]] > 0.5f;

        float wetSum[2][kSubBlock] {}, drySum[2][kSubBlock] {};
        for (int b = 0; b < numBands; ++b)
        {
            const auto* bi = ix.band[b];
            BandParams p;
            p.style    = juce::roundToInt (table.toReal (bi[bpStyle], baseNorm[bi[bpStyle]]));
            p.drive01  = R (bi[bpDrive]) * 0.01f;
            p.drivePan = R (bi[bpDrivePan]);
            p.mix01    = R (bi[bpMix]) * 0.01f;
            p.fb01     = R (bi[bpFb]) * 0.01f;
            p.fbFreq   = R (bi[bpFbFreq]);
            p.dyn      = R (bi[bpDyn]);
            p.bass     = R (bi[bpBass]);  p.mid = R (bi[bpMid]);  p.treble = R (bi[bpTreble]);  p.pres = R (bi[bpPres]);
            p.levelDb  = R (bi[bpLevel]); p.levelPan = R (bi[bpLevelPan]);
            p.cream01  = cream;
            p.unrestricted = unrestricted;

            const bool on = baseNorm[bi[bpOn]] > 0.5f;
            const bool audible = anySolo ? baseNorm[bi[bpSolo]] > 0.5f : baseNorm[bi[bpMute]] < 0.5f;
            const float onT = on ? 1.0f : 0.0f, audT = audible ? 1.0f : 0.0f;
            p.needDry = p.mix01 < 0.99999f || mix < 0.99999f || mixPrev < 0.99999f || ! on || onFade[b] < 1.0f;

            float* wl = wetBuf.getWritePointer (b * 2); float* wr = wetBuf.getWritePointer (b * 2 + 1);
            float* dl = dryBuf.getWritePointer (b * 2); float* dr = dryBuf.getWritePointer (b * 2 + 1);
            bands[b].process (bl[b], br[b], n, p, wl, wr, dl, dr);

            const float of0 = onFade[b], af0 = audFade[b];
            const float ofStep = juce::jlimit (-fadeStep * (float) n, fadeStep * (float) n, onT - of0);
            const float afStep = juce::jlimit (-fadeStep * (float) n, fadeStep * (float) n, audT - af0);
            for (int i = 0; i < n; ++i)
            {
                const float t = (float) (i + 1) / (float) n;
                const float of = of0 + ofStep * t, af = af0 + afStep * t;
                drySum[0][i] += dl[i]; drySum[1][i] += dr[i];
                wetSum[0][i] += af * (dl[i] + of * (wl[i] - dl[i]));
                wetSum[1][i] += af * (dr[i] + of * (wr[i] - dr[i]));
            }
            onFade[b] = of0 + ofStep; audFade[b] = af0 + afStep;
        }

        // ---- wyjście: mix globalny, M/S, poziom, CREAM clip, bypass, analizator -------------------
        const int audition = auditionSource.load (std::memory_order_relaxed);
        const float bypassTarget = bypass ? 1.0f : 0.0f;
        float pkIn = 0.0f, pkOut = 0.0f;
        const int lat = juce::jlimit (0, bypassLen - 1, getLatency (curHq, curLinear));
        int start1, size1, start2, size2;
        analyzerFifo.prepareToWrite (n, start1, size1, start2, size2);

        for (int i = 0; i < n; ++i)
        {
            const float t = (float) (i + 1) / (float) n;
            const float m = mixPrev + (mix - mixPrev) * t;
            float o[2];
            for (int ch = 0; ch < 2; ++ch)
            {
                const float dry = drySum[ch][i] / juce::jmax (1.0e-3f, inT[ch]);
                o[ch] = dry + m * (wetSum[ch][i] - dry);
            }
            if (ms) { const float l = o[0] + o[1], r = o[0] - o[1]; o[0] = l; o[1] = r; }

            // opóźniony surowy sygnał do bypassu
            bypassDelay.setSample (0, bypassPos, raw[0][i]);
            bypassDelay.setSample (1, bypassPos, raw[1][i]);
            int rp = bypassPos - lat; if (rp < 0) rp += bypassLen + 1;
            bypassPos = (bypassPos + 1) % (bypassLen + 1);

            bypassFade += (bypassTarget - bypassFade) * 0.003f;
            if (modeState == 1) { modeFade -= 1.0f / 256.0f; if (modeFade <= 0.0f) { modeFade = 0.0f; modeState = 3; } }
            else if (modeState == 2) { modeFade += 1.0f / 256.0f; if (modeFade >= 1.0f) { modeFade = 1.0f; modeState = 0; } }

            for (int ch = 0; ch < 2; ++ch)
            {
                float v = creamClip (o[ch] * (outG[ch] + (outT[ch] - outG[ch]) * t));
                const float d = bypassDelay.getSample (ch, rp);
                v = v + bypassFade * (d - v);
                v *= modeFade;
                if (audition == 1 && sc != nullptr && ch < scCh && sc[ch] != nullptr) v = sc[ch][pos + i];
                else if (audition >= 2 && audition - 2 < numBands) v = (ch == 0 ? bl : br)[audition - 2][i];
                if (ch < nCh) io[ch][pos + i] = v;
                pkIn = juce::jmax (pkIn, std::abs (raw[ch][i]));
                pkOut = juce::jmax (pkOut, std::abs (v));
            }

            const float mono = 0.5f * (io[0][pos + i] + (nCh > 1 ? io[1][pos + i] : io[0][pos + i]));
            if (i < size1) analyzerBuf[(size_t) (start1 + i)] = mono;
            else if (i - size1 < size2) analyzerBuf[(size_t) (start2 + i - size1)] = mono;
        }
        analyzerFifo.finishedWrite (size1 + size2);
        mixPrev = mix;
        outG[0] = outT[0]; outG[1] = outT[1];
        meterIn.store (juce::jmax (pkIn, meterIn.load() * 0.95f));
        meterOut.store (juce::jmax (pkOut, meterOut.load() * 0.95f));

        // przełączenie trybu po wyciszeniu
        if (modeState == 3)
        {
            if (pendingHq != curHq || pendingLinear != curLinear)
            {
                curHq = pendingHq; curLinear = pendingLinear;
                for (auto& b : bands) { b.setMode (curHq, curLinear); b.reset(); }
                xover.setLinearPhase (curLinear);
                xover.reset();
            }
            else
                for (int b = curBands; b < pendingBands; ++b) bands[b].reset();
            curBands = pendingBands;
            modeState = 2;
        }
    }
}
