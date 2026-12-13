#include "SatAI.h"
#include "DSP/SatEngine.h"
#include <algorithm>
#include <cmath>

#ifndef PL
 #define PL(x) juce::String::fromUTF8 (x)
#endif

namespace msp
{
    namespace
    {
        enum Style { SubtleTube = 0, CleanTube, WarmTube, CreamyTube, BrokenTube,
                     SubtleTape, CleanTape, WarmTape, ExtremeTape,
                     SubtleSat, GentleSat, HeavySat,
                     SubtleTrafo, GentleTrafo, WarmTrafo,
                     USClean, USCrunch, UKCrunch, UKLead, SmoothAmp, CrunchyAmp, ScreamAmp,
                     Smudge, Breakdown, Foldback, Rectify, Destroy, CreamFuzz };

        struct BandPlan { int style[SatAI::numCharacters]; float driveWeight; float dyn; float mix; };
        struct Plan     { int numBands; float xover[3]; BandPlan band[4]; float refLow, refLowMid, refHigh; bool linear; float globalMix; };

        //                       Cream         Warm          Punchy        Aggressive     Lo-Fi
        const Plan plans[SatAI::numTargets] = {
            /* Lead Vocal */ { 3, { 220, 3800, 0 },
                               { { { SubtleTrafo, WarmTrafo,  GentleTrafo, WarmTrafo,   WarmTrafo },  0.55f,  0.0f, 1.0f },
                                 { { CreamyTube,  WarmTube,   CleanTube,   BrokenTube,  Smudge },     1.00f, 10.0f, 1.0f },
                                 { { SubtleTape,  CleanTape,  SubtleTape,  GentleSat,   Destroy },    0.55f,  0.0f, 0.8f } },
                               0.03f, 0.25f, 0.10f, false, 1.0f },
            /* Backing Vocals */ { 2, { 320, 0, 0 },
                               { { { SubtleTape,  WarmTape,   CleanTape,   ExtremeTape, ExtremeTape }, 0.6f, 0.0f, 1.0f },
                                 { { CreamyTube,  WarmTape,   CleanTube,   WarmTube,    Smudge },      1.0f, 0.0f, 1.0f } },
                               0.02f, 0.25f, 0.11f, false, 1.0f },
            /* Drums */      { 3, { 110, 3000, 0 },
                               { { { GentleTrafo, WarmTrafo,  WarmTrafo,   HeavySat,    Breakdown },   0.8f, 20.0f, 1.0f },
                                 { { CleanTape,   WarmTape,   GentleSat,   UKCrunch,    Destroy },     1.0f, 35.0f, 1.0f },
                                 { { SubtleTape,  CleanTape,  CleanTape,   GentleSat,   Rectify },     0.6f, 15.0f, 0.9f } },
                               0.30f, 0.25f, 0.15f, false, 1.0f },
            /* Bass */       { 2, { 190, 0, 0 },
                               { { { CleanTube,   WarmTube,   GentleTrafo, WarmTube,    Breakdown },   0.5f,  0.0f, 1.0f },
                                 { { GentleSat,   WarmTape,   GentleSat,   USCrunch,    CreamFuzz },   1.0f, 10.0f, 1.0f } },
                               0.60f, 0.25f, 0.02f, false, 1.0f },
            /* Mix Bus */    { 3, { 120, 4200, 0 },
                               { { { SubtleTape,  WarmTape,   CleanTape,   WarmTape,    ExtremeTape }, 0.8f,  0.0f, 1.0f },
                                 { { SubtleTape,  WarmTape,   CleanTape,   ExtremeTape, Smudge },      1.0f, 10.0f, 1.0f },
                                 { { SubtleTape,  CleanTape,  SubtleTape,  CleanTape,   Destroy },     0.6f,  0.0f, 0.9f } },
                               0.28f, 0.25f, 0.08f, false, 1.0f },
            /* Mastering */  { 3, { 100, 5000, 0 },
                               { { { SubtleTrafo, SubtleTape, SubtleTape,  CleanTape,   WarmTape },    0.7f,  0.0f, 1.0f },
                                 { { SubtleTape,  SubtleTape, SubtleSat,   CleanTape,   WarmTape },    1.0f,  5.0f, 1.0f },
                                 { { SubtleSat,   SubtleTape, SubtleSat,   SubtleTape,  CleanTape },   0.5f,  0.0f, 1.0f } },
                               0.28f, 0.25f, 0.08f, true, 0.75f },
            /* Guitars/Keys */ { 2, { 300, 0, 0 },
                               { { { SubtleTrafo, WarmTrafo,  GentleTrafo, WarmTube,    Smudge },      0.6f,  0.0f, 1.0f },
                                 { { CreamyTube,  WarmTube,   CleanTube,   UKCrunch,    Destroy },     1.0f,  5.0f, 1.0f } },
                               0.12f, 0.30f, 0.08f, false, 1.0f },
            /* Synths */     { 3, { 150, 2500, 0 },
                               { { { GentleTrafo, WarmTrafo,  GentleTrafo, HeavySat,    Breakdown },   0.6f,  0.0f, 1.0f },
                                 { { CreamyTube,  WarmTape,   GentleSat,   CrunchyAmp,  Foldback },    1.0f, 10.0f, 1.0f },
                                 { { SubtleTape,  CleanTape,  SubtleTape,  HeavySat,    Destroy },     0.6f,  0.0f, 0.9f } },
                               0.15f, 0.25f, 0.10f, false, 1.0f },
        };

        // docelowa energia dodanych harmonicznych (dB względem sygnału)
        const float harmTarget[SatAI::numCharacters] = { -34.0f, -26.0f, -29.0f, -16.0f, -14.0f };
        const float dynCharacter[SatAI::numCharacters] = { 0.0f, 0.0f, 25.0f, 10.0f, 0.0f };

        juce::String f1 (float v) { return juce::String (v, 1); }
        juce::String hz (float f) { return f >= 1000.0f ? juce::String (f / 1000.0f, 1) + " kHz" : juce::String (juce::roundToInt (f)) + " Hz"; }

        // najgłośniejszy fragment (max ~3 s) - szybsza symulacja
        void loudestSection (const AnalysisResult& r, std::vector<float>& L, std::vector<float>& R)
        {
            const size_t n = std::min (r.left.size(), r.right.size());
            const size_t want = std::min (n, (size_t) (r.sampleRate * 3.0));
            size_t best = 0; double bestE = -1.0;
            const size_t step = (size_t) std::max (1.0, r.sampleRate * 0.25);
            for (size_t s = 0; s + want <= n; s += step)
            {
                double e = 0.0;
                for (size_t i = s; i < s + want; i += 8) e += (double) r.left[i] * r.left[i] + (double) r.right[i] * r.right[i];
                if (e > bestE) { bestE = e; best = s; }
            }
            L.assign (r.left.begin() + (std::ptrdiff_t) best, r.left.begin() + (std::ptrdiff_t) (best + want));
            R.assign (r.right.begin() + (std::ptrdiff_t) best, r.right.begin() + (std::ptrdiff_t) (best + want));
        }

        void render (const ParamTable& t, const std::map<juce::String, float>& values, double fs,
                     std::vector<float>& L, std::vector<float>& R)
        {
            std::vector<float> norm;
            for (int i = 0; i < t.size(); ++i) norm.push_back (t.toNorm (i, t[i].def));
            for (auto& kv : values) { const int i = t.indexOf (kv.first); if (i >= 0) norm[(size_t) i] = t.toNorm (i, kv.second); }
            norm[(size_t) t.idx.linear] = 0.0f;   // symulacja: tryb minimalnofazowy (szybciej, ta sama ilość harmonicznych)
            norm[(size_t) t.idx.hq] = 0.0f;

            SatEngine eng (t);
            eng.prepare (fs, 512);
            eng.setModulationEnabled (false);
            HostInfo host;
            for (size_t pos = 0; pos < L.size(); pos += 512)
            {
                const int n = (int) std::min ((size_t) 512, L.size() - pos);
                float* io[2] = { L.data() + pos, R.data() + pos };
                eng.process (io, 2, n, nullptr, 0, nullptr, host, norm.data());
            }
        }

        float harmonicsBetween (const ParamTable& t, std::map<juce::String, float> values, double fs,
                                const std::vector<float>& srcL, const std::vector<float>& srcR)
        {
            // odniesienie: identyczny tor wysterowany 60 dB ciszej (praktycznie liniowy), potem z powrotem +60 dB.
            // Różnica = harmoniczne i kompresja dodane przez nieliniowość - nie przez filtry czy dynamikę.
            values[GP::unrestrict] = 1.0f;
            constexpr float kLow = 0.001f;
            auto L0 = srcL, R0 = srcR, L1 = srcL, R1 = srcR;
            for (auto& x : L0) x *= kLow;
            for (auto& x : R0) x *= kLow;
            render (t, values, fs, L0, R0);
            for (auto& x : L0) x /= kLow;
            for (auto& x : R0) x /= kLow;
            render (t, values, fs, L1, R1);

            const size_t skip = std::min (L0.size() / 3, (size_t) (fs * 0.5));
            double eRef = 0.0, eDiff = 0.0;
            for (size_t i = skip; i < L0.size(); ++i)
            {
                const double d0 = L1[i] - L0[i], d1 = R1[i] - R0[i];
                eDiff += d0 * d0 + d1 * d1;
                eRef  += (double) L0[i] * L0[i] + (double) R0[i] * R0[i];
            }
            if (eRef < 1.0e-12) return -100.0f;
            return (float) (10.0 * std::log10 (eDiff / eRef + 1.0e-12));
        }
    }

    juce::StringArray SatAI::targetNames()
    {
        return { "Lead Vocal", "Backing Vocals", PL ("Perkusja"), "Bas", "Mix Bus", "Mastering", PL ("Gitary / Klawisze"), "Syntezatory" };
    }

    juce::StringArray SatAI::characterNames()
    {
        return { PL ("Kremowy / subtelny"), PL ("Ciepły"), PL ("Punch"), PL ("Agresywny"), "Lo-Fi" };
    }

    float SatAI::measureHarmonics (const AnalysisResult& r, const std::map<juce::String, float>& values)
    {
        std::vector<float> L, R;
        loudestSection (r, L, R);
        if (L.size() < 4096) return -100.0f;
        return harmonicsBetween (ParamTable::get(), values, r.sampleRate, L, R);
    }

    SatAI::Suggestion SatAI::suggest (const AnalysisResult& r, int target, int character, std::atomic<float>* progress)
    {
        target = juce::jlimit (0, numTargets - 1, target);
        character = juce::jlimit (0, numCharacters - 1, character);
        const auto& plan = plans[target];
        const auto& t = ParamTable::get();
        auto setProg = [progress] (float p) { if (progress != nullptr) progress->store (p); };

        Suggestion s;
        auto& v = s.values;
        juce::StringArray why;

        // ---- 1. analiza ------------------------------------------------------------------------
        const float total = std::max (1.0e-6f, r.lowRatio + r.lowMidRatio + r.midRatio + r.highRatio);
        const float low = r.lowRatio / total, lowMid = r.lowMidRatio / total, high = r.highRatio / total;
        why.add (PL ("Analiza: RMS ") + f1 (r.rmsDb) + " dB, crest " + f1 (r.crestDb) + " dB, transjenty " + f1 (r.onsetsPerSec) + "/s");
        why.add (PL ("Widmo: dół ") + juce::String (juce::roundToInt (low * 100)) + "%, nisko-środek " + juce::String (juce::roundToInt (lowMid * 100))
                 + "%, góra " + juce::String (juce::roundToInt (high * 100)) + "%, szerokość stereo " + juce::String (juce::roundToInt (r.stereoWidth * 100)) + "%");

        // ---- 2. pasma i zwrotnice (dopasowanie do rozkładu energii) -------------------------
        const int nb = plan.numBands;
        s.numBands = nb;
        v[GP::bands] = (float) nb;
        float xo[3] = { plan.xover[0], plan.xover[1], plan.xover[2] };
        if (nb >= 2)
        {
            // dużo dołu -> niższa pierwsza zwrotnica (bas osobno), mało -> wyżej
            xo[0] *= juce::jlimit (0.75f, 1.3f, std::pow (plan.refLow / std::max (0.005f, low), 0.15f));
            if (nb >= 3)
                xo[1] *= juce::jlimit (0.8f, 1.25f, std::pow (std::max (0.005f, high) / plan.refHigh, 0.2f));
        }
        for (int x = 0; x < kMaxXovers; ++x)
        {
            const float f = x < nb - 1 ? xo[x] : kDefaultXover[x];
            v[xoverFreqId (x)] = f;
            v[xoverSlopeId (x)] = 2.0f;                       // 24 dB/okt
        }
        v[GP::linear] = plan.linear ? 1.0f : 0.0f;
        v[GP::mix] = plan.globalMix * 100.0f;
        v[GP::cream] = character == lofi ? 40.0f : (character == aggressive ? 55.0f : 70.0f);
        v[GP::hq] = 0.0f;

        juce::String bandsTxt;
        for (int b = 0; b < nb; ++b)
        {
            const auto& bp = plan.band[b];
            v[bandId (b, BP::on)] = 1.0f;
            v[bandId (b, BP::style)] = (float) bp.style[character];
            v[bandId (b, BP::mix)] = bp.mix * 100.0f;
            v[bandId (b, BP::dyn)] = juce::jlimit (-100.0f, 100.0f, bp.dyn + dynCharacter[character] * (b == 0 ? 0.6f : 1.0f)
                                                    + (r.crestDb > 16.0f ? -5.0f : 0.0f));
            v[bandId (b, BP::level)] = 0.0f;
            const float lo = b == 0 ? 20.0f : xo[b - 1], hi = b == nb - 1 ? 20000.0f : xo[b];
            bandsTxt << "\n  " << hz (lo) << " - " << hz (hi) << ": " << styleDef ((int) v[bandId (b, BP::style)]).name;
        }

        // ---- 3. barwa (porównanie z profilem celu) ------------------------------------------
        juce::StringArray toneTxt;
        {
            const int top = nb - 1;
            const float hiDiff = 10.0f * std::log10 (std::max (0.002f, high) / plan.refHigh);
            if (hiDiff < -2.0f) { const float g = juce::jlimit (0.0f, 4.0f, -hiDiff * 0.5f); v[bandId (top, BP::pres)] = g; toneTxt.add (PL ("ciemny materiał -> Presence +") + f1 (g) + " dB"); }
            else if (hiDiff > 2.5f) { const float g = juce::jlimit (-4.0f, 0.0f, -hiDiff * 0.5f); v[bandId (top, BP::treble)] = g; toneTxt.add (PL ("ostra góra -> Treble ") + f1 (g) + " dB"); }

            const float lmDiff = 10.0f * std::log10 (std::max (0.002f, lowMid) / plan.refLowMid);
            if (lmDiff > 1.5f) { const int b = nb >= 3 ? 1 : 0; const float g = juce::jlimit (-3.0f, 0.0f, -lmDiff * 0.6f); v[bandId (b, BP::mid)] = g; toneTxt.add (PL ("zamulony nisko-środek -> Mid ") + f1 (g) + " dB"); }

            const float loDiff = 10.0f * std::log10 (std::max (0.002f, low) / plan.refLow);
            if (loDiff < -3.0f && target != leadVocal && target != backingVocals) { const float g = juce::jlimit (0.0f, 3.0f, -loDiff * 0.3f); v[bandId (0, BP::bass)] = g; toneTxt.add (PL ("mało dołu -> Bass +") + f1 (g) + " dB"); }
            else if (loDiff > 3.0f) { const float g = juce::jlimit (-3.0f, 0.0f, -loDiff * 0.3f); v[bandId (0, BP::bass)] = g; toneTxt.add (PL ("nadmiar dołu -> Bass ") + f1 (g) + " dB"); }
        }

        // ---- 4. drive: bisekcja na symulacji silnika ------------------------------------------
        std::vector<float> L, R;
        loudestSection (r, L, R);
        s.targetDb = harmTarget[character];
        float driveScale = 40.0f, achieved = -100.0f;
        auto applyDrive = [&] (float scale)
        {
            for (int b = 0; b < nb; ++b)
                v[bandId (b, BP::drive)] = juce::jlimit (0.0f, 100.0f, scale * plan.band[b].driveWeight);
        };

        if (L.size() >= 4096)
        {
            float lo = 0.0f, hi = 100.0f;
            for (int it = 0; it < 7; ++it)
            {
                const float mid = 0.5f * (lo + hi);
                applyDrive (mid);
                const float h = harmonicsBetween (t, v, r.sampleRate, L, R);
                if (h < s.targetDb) lo = mid; else hi = mid;
                setProg (0.1f + 0.85f * (float) (it + 1) / 7.0f);
            }
            driveScale = 0.5f * (lo + hi);
            applyDrive (driveScale);
            achieved = harmonicsBetween (t, v, r.sampleRate, L, R);

            // styl zniekształca już przy minimalnym drive (np. wzmacniacze) -> równoległa saturacja: mniejszy mix pasm
            if (achieved > s.targetDb + 1.0f)
            {
                float mlo = 0.1f, mhi = 1.0f;
                auto applyMix = [&] (float m) { for (int b = 0; b < nb; ++b) v[bandId (b, BP::mix)] = 100.0f * plan.band[b].mix * m; };
                for (int it = 0; it < 6; ++it)
                {
                    const float mid = 0.5f * (mlo + mhi);
                    applyMix (mid);
                    const float h = harmonicsBetween (t, v, r.sampleRate, L, R);
                    if (h < s.targetDb) mlo = mid; else mhi = mid;
                }
                applyMix (0.5f * (mlo + mhi));
                achieved = harmonicsBetween (t, v, r.sampleRate, L, R);
                why.add (PL ("Styl mocno zniekształca już przy małym drive - AI zmniejszyło mix pasm (saturacja równoległa)."));
            }
        }
        else
            applyDrive (driveScale);
        s.harmonicsDb = achieved;
        setProg (1.0f);

        // ---- 5. nazwa i wyjaśnienie -----------------------------------------------------------------
        s.name = "AI " + targetNames()[target] + " - " + characterNames()[character];
        juce::String e;
        e << why.joinIntoString ("\n") << "\n\n";
        e << PL ("Pasma (") << nb << "):" << bandsTxt << "\n";
        for (int b = 0; b < nb; ++b)
            e << PL ("  Pasmo ") << (b + 1) << ": drive " << juce::roundToInt (v[bandId (b, BP::drive)]) << "%, dynamika "
              << juce::roundToInt (v[bandId (b, BP::dyn)]) << ", mix " << juce::roundToInt (v[bandId (b, BP::mix)]) << "%\n";
        if (! toneTxt.isEmpty()) e << PL ("Barwa: ") << toneTxt.joinIntoString ("; ") << "\n";
        if (plan.linear) e << PL ("Linear Phase: włączone (mastering), mix globalny ") << juce::roundToInt (plan.globalMix * 100) << "%\n";
        e << PL ("Harmoniczne: cel ") << f1 (s.targetDb) << " dB";
        if (achieved > -99.0f) e << PL (", osiągnięto ") << f1 (achieved) << PL (" dB (symulacja na Twoim nagraniu)");
        e << PL ("\nCREAM ") << juce::roundToInt (v[GP::cream]) << PL ("% - wygładzanie ostrych harmonicznych zawsze aktywne.");
        s.explanation = e;
        return s;
    }
}
