#include "ModEngine.h"
#include "Common/ParamTable.h"

namespace msp
{
    // ---- identyfikatory --------------------------------------------------------------------
    juce::String SourceId::toString() const
    {
        switch (type)
        {
            case SrcType::Lfo:  return "lfo" + juce::String (index);
            case SrcType::Eg:   return "eg" + juce::String (index);
            case SrcType::Ef:   return "ef" + juce::String (index);
            case SrcType::Midi: return "midi" + juce::String (index);
            case SrcType::Xy:   return "xy" + juce::String (index / 2) + (index % 2 == 0 ? "x" : "y");
            case SrcType::None:
            default:            return {};
        }
    }

    SourceId SourceId::fromString (const juce::String& s)
    {
        SourceId id;
        if (s.startsWith ("lfo"))       { id.type = SrcType::Lfo;  id.index = s.substring (3).getIntValue(); }
        else if (s.startsWith ("eg"))   { id.type = SrcType::Eg;   id.index = s.substring (2).getIntValue(); }
        else if (s.startsWith ("ef"))   { id.type = SrcType::Ef;   id.index = s.substring (2).getIntValue(); }
        else if (s.startsWith ("midi")) { id.type = SrcType::Midi; id.index = s.substring (4).getIntValue(); }
        else if (s.startsWith ("xy"))
        {
            id.type = SrcType::Xy;
            id.index = s.substring (2, s.length() - 1).getIntValue() * 2 + (s.endsWith ("y") ? 1 : 0);
        }
        return id;
    }

    juce::String SourceId::displayName() const
    {
        switch (type)
        {
            case SrcType::Lfo:  return "Step LFO " + juce::String (index + 1);
            case SrcType::Eg:   return "Envelope " + juce::String (index + 1);
            case SrcType::Ef:   return "Follower " + juce::String (index + 1);
            case SrcType::Midi: return "MIDI " + juce::String (index + 1);
            case SrcType::Xy:   return "XY " + juce::String (index / 2 + 1) + (index % 2 == 0 ? " X" : " Y");
            case SrcType::None:
            default:            return "-";
        }
    }

    static const char* srcParamNames[] = { "freq", "glide", "balance", "phase", "thresh" };

    juce::String Target::toString (const ParamTable& table) const
    {
        switch (type)
        {
            case TgtType::Param:    return "p:" + table[index].id;
            case TgtType::SrcParam: return "s:" + src.toString() + ":" + srcParamNames[juce::jlimit (0, 4, srcParam)];
            case TgtType::Slot:     return "slot:" + juce::String (index);
            case TgtType::None:
            default:                return {};
        }
    }

    Target Target::fromString (const juce::String& s, const ParamTable& table)
    {
        Target t;
        if (s.startsWith ("p:"))
        {
            t.index = table.indexOf (s.substring (2));
            t.type = t.index >= 0 ? TgtType::Param : TgtType::None;
        }
        else if (s.startsWith ("s:"))
        {
            auto parts = juce::StringArray::fromTokens (s.substring (2), ":", "");
            if (parts.size() == 2)
            {
                t.type = TgtType::SrcParam;
                t.src = SourceId::fromString (parts[0]);
                for (int i = 0; i < 5; ++i) if (parts[1] == srcParamNames[i]) t.srcParam = i;
            }
        }
        else if (s.startsWith ("slot:"))
        {
            t.type = TgtType::Slot;
            t.index = s.substring (5).getIntValue();
        }
        return t;
    }

    // ---- silnik --------------------------------------------------------------------------------
    void ModEngine::prepare (double sampleRate, int numParams)
    {
        fs = sampleRate;
        offsets.assign ((size_t) numParams, 0.0f);
        modulated.assign ((size_t) numParams, 0);
        reset();
    }

    void ModEngine::reset()
    {
        for (auto& s : lfoSt) s = LfoState();
        for (auto& s : egSt)  s = EgState();
        for (auto& s : efSt)  s = EfState();
        std::fill (std::begin (srcOffset), std::end (srcOffset), 0.0f);
        notesHeld = 0;
    }

    void ModEngine::handleMidi (const juce::MidiMessage& m)
    {
        if (m.isNoteOn())
        {
            velocity = m.getFloatVelocity();
            noteNum = (float) m.getNoteNumber() / 127.0f;
            ++notesHeld;
            noteOnEvent = true;
            if (notesHeld == 1) legatoStart = true;
        }
        else if (m.isNoteOff())                notesHeld = juce::jmax (0, notesHeld - 1);
        else if (m.isAllNotesOff() || m.isAllSoundOff()) notesHeld = 0;
        else if (m.isPitchWheel())             pitchBend = (float) (m.getPitchWheelValue() - 8192) / 8192.0f;
        else if (m.isController())             cc[m.getControllerNumber() & 127] = (float) m.getControllerValue() / 127.0f;
        else if (m.isChannelPressure())        aftertouch = (float) m.getChannelPressureValue() / 127.0f;
        else if (m.isAftertouch())             aftertouch = (float) m.getAfterTouchValue() / 127.0f;
    }

    static float curveShape (float x, int curve)
    {
        switch (curve)
        {
            case curveSqr:  return x * x;
            case curveSqrt: return std::sqrt (x);
            case curveSine: return 0.5f - 0.5f * std::cos (juce::MathConstants<float>::pi * x);
            default:        return x;
        }
    }

    float ModEngine::lfoValueAt (const LfoCfg& c, float p, const float* randomValues)
    {
        const int n = juce::jlimit (1, kMaxSteps, c.numSteps);
        const float s = juce::jlimit (0.0f, 0.99999f, p) * (float) n;
        const int i = juce::jlimit (0, n - 1, (int) s);
        const float frac = s - (float) i;
        const int nx = (i + 1) % n;
        auto val = [&] (int k)
        {
            float v = c.random[k] && randomValues != nullptr ? randomValues[k] : c.value[k];
            if (c.snap) v = std::round ((v + 1.0f) * 12.0f) / 12.0f - 1.0f;
            return v;
        };
        const float vi = val (i), vn = val (nx);
        const float g = juce::jlimit (0.0f, 1.0f, c.globalGlide + c.glide[i]);
        if (g <= 1.0e-4f || frac < 1.0f - g)
            return vi;
        const float t = (frac - (1.0f - g)) / g;
        return vi + (vn - vi) * curveShape (t, c.curve[i]);
    }

    float ModEngine::evalLfo (int i, int n, const HostInfo& host)
    {
        const auto& c = cfg.lfo[i];
        auto& st = lfoSt[i];
        const float* so = srcOffset + i * 4;

        static constexpr double bars[] = { 16, 8, 4, 2, 1, 0.5, 0.25, 0.125, 0.0625, 0.03125, 0.015625 };
        if (c.sync)
        {
            const double off = juce::jlimit (0.5, 2.0, (double) c.offset * std::pow (2.0, (double) so[spLfoFreq]));
            const double cycleBeats = bars[juce::jlimit (0, 10, c.syncIndex)] * 4.0 * off;
            if (host.playing && host.bpm > 0.0)
                st.phase = std::fmod (host.ppq / cycleBeats, 1.0);
            else
                st.phase += (double) n / fs * (host.bpm / 60.0) / cycleBeats;
        }
        else
        {
            const double f = juce::jlimit (0.02, 500.0, (double) c.freqHz * std::pow (2.0, 5.0 * (double) so[spLfoFreq]));
            st.phase += f * (double) n / fs;
        }

        if ((c.midiMode == midiRetrigger && noteOnEvent) || (c.midiMode == midiLegato && legatoStart))
            st.phase = 0.0;
        st.phase -= std::floor (st.phase);

        float p = (float) st.phase + c.phase + so[spLfoPhase];
        p -= std::floor (p);
        const float h = 0.5f + 0.45f * juce::jlimit (-1.0f, 1.0f, c.balance + so[spLfoBalance]);
        p = p < h ? 0.5f * p / h : 0.5f + 0.5f * (p - h) / (1.0f - h);

        const int step = juce::jlimit (0, juce::jmax (1, c.numSteps) - 1, (int) (p * (float) c.numSteps));
        if (step != st.lastStep)
        {
            if (c.random[step])
            {
                rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
                st.randVals[step] = (float) rng * (2.0f / 4294967295.0f) - 1.0f;
            }
            st.lastStep = step;
        }

        LfoCfg tmp = c;
        tmp.globalGlide = c.globalGlide + so[spLfoGlide];
        const float v = lfoValueAt (tmp, p, st.randVals);
        st.out += 0.5f * (v - st.out);
        return st.out;
    }

    static float egShape (float x, float s)
    {
        x = juce::jlimit (0.0f, 1.0f, x);
        return s >= 0.0f ? 1.0f - std::pow (1.0f - x, 1.0f + 4.0f * s) : std::pow (x, 1.0f + 4.0f * -s);
    }

    float ModEngine::evalEg (int i, int n, const float* levels)
    {
        const auto& c = cfg.eg[i];
        auto& st = egSt[i];
        const float dt = (float) n / (float) fs;

        bool gate;
        if (c.trigger == trigMidi)
        {
            gate = notesHeld > 0;
            if (noteOnEvent) { st.stage = 1; st.t = 0.0f; st.startLevel = st.level; }
        }
        else
        {
            const float lev = levels[juce::jlimit (0, 7, c.trigger)];
            const float thr = juce::Decibels::decibelsToGain (c.thresholdDb + 48.0f * srcOffset[kMaxLfo * 4 + i]);
            gate = st.gate ? lev > thr * 0.7f : lev > thr;
        }

        if (gate && ! st.gate) { st.stage = 1; st.t = 0.0f; st.startLevel = st.level; }
        if (! gate && st.gate && st.stage >= 1 && st.stage <= 4) { st.stage = 5; st.t = 0.0f; }
        st.gate = gate;

        switch (st.stage)
        {
            case 1: st.t += dt; if (st.t >= c.delay) { st.stage = 2; st.t = 0.0f; st.startLevel = st.level; } break;
            case 2:
            {
                st.t += dt;
                const float x = c.attack <= 1.0e-4f ? 1.0f : st.t / c.attack;
                st.level = st.startLevel + (1.0f - st.startLevel) * egShape (x, c.aSlope);
                if (x >= 1.0f) { st.stage = 3; st.t = 0.0f; }
                break;
            }
            case 3:
            {
                st.t += dt;
                const float x = c.decay <= 1.0e-4f ? 1.0f : st.t / c.decay;
                st.level = 1.0f + (c.sustain - 1.0f) * egShape (x, c.dSlope);
                if (x >= 1.0f) st.stage = 4;
                break;
            }
            case 4: st.level = c.sustain; break;
            case 5: st.t += dt; if (st.t >= c.hold) { st.stage = 6; st.t = 0.0f; st.startLevel = st.level; } break;
            case 6:
            {
                st.t += dt;
                const float x = c.release <= 1.0e-4f ? 1.0f : st.t / c.release;
                st.level = st.startLevel * (1.0f - egShape (x, c.rSlope));
                if (x >= 1.0f) { st.level = 0.0f; st.stage = 0; }
                break;
            }
            default: break;
        }

        st.out = c.neutral ? st.level - c.sustain : st.level;
        return st.out;
    }

    float ModEngine::evalEf (int i, int n, const float* levels)
    {
        const auto& c = cfg.ef[i];
        auto& st = efSt[i];
        const float lev = levels[juce::jlimit (0, 7, c.trigger == trigMidi ? 0 : c.trigger)];
        auto coef = [this, n] (float sec) { return 1.0f - std::exp (-(float) n / ((float) fs * juce::jmax (1.0e-4f, sec))); };

        if (! c.transient)
        {
            const float target = juce::jlimit (0.0f, 1.0f, (juce::Decibels::gainToDecibels (lev, -60.0f) + 60.0f) / 60.0f);
            st.env += (target > st.env ? coef (c.attack) : coef (c.release)) * (target - st.env);
            st.out = st.env;
        }
        else
        {
            st.env  += (lev > st.env ? coef (juce::jmin (c.attack, 0.002f)) : coef (0.02f)) * (lev - st.env);
            st.slow += (st.env > st.slow ? coef (0.05f) : coef (0.3f)) * (st.env - st.slow);
            const float tr = juce::jlimit (0.0f, 1.0f, juce::jmax (0.0f, st.env - st.slow) / (st.slow + 1.0e-3f) * 0.5f);
            st.out += (tr > st.out ? 1.0f : coef (c.release)) * (tr - st.out);
        }
        return st.out;
    }

    float ModEngine::evalMidi (int i) const
    {
        const auto& c = cfg.midi[i];
        float v = 0.0f;
        switch (c.input)
        {
            case miVelocity:   v = velocity; break;
            case miPitchBend:  v = pitchBend; break;
            case miModWheel:   v = cc[1]; break;
            case miAftertouch: v = aftertouch; break;
            case miNote:       v = noteNum; break;
            default:           v = cc[juce::jlimit (0, 127, c.cc)]; break;
        }
        const float sgn = v < 0.0f ? -1.0f : 1.0f;
        float a = std::abs (v);
        switch (c.curve)
        {
            case mcExp:    a = (std::exp2 (4.0f * a) - 1.0f) / 15.0f; break;
            case mcLog:    a = std::log (1.0f + 15.0f * a) / std::log (16.0f); break;
            case mcSquare: a = a * a; break;
            case mcSqrt:   a = std::sqrt (a); break;
            case mcSine:   a = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::pi * a); break;
            default: break;
        }
        return sgn * a;
    }

    float ModEngine::getSourceValue (SourceId id) const noexcept
    {
        switch (id.type)
        {
            case SrcType::Lfo:  return lfoSt[juce::jlimit (0, kMaxLfo - 1, id.index)].out;
            case SrcType::Eg:   return egSt[juce::jlimit (0, kMaxEg - 1, id.index)].out;
            case SrcType::Ef:   return efSt[juce::jlimit (0, kMaxEf - 1, id.index)].out;
            case SrcType::Midi: return evalMidi (juce::jlimit (0, kMaxMidi - 1, id.index));
            case SrcType::Xy:
            {
                const int pad = juce::jlimit (0, kNumXy - 1, id.index / 2);
                return xyVal[pad][id.index % 2];
            }
            case SrcType::None:
            default: return 0.0f;
        }
    }

    void ModEngine::advance (int n, const float* levels, const HostInfo& host, const float* xyValues)
    {
        for (int p = 0; p < kNumXy; ++p)
            for (int a = 0; a < 2; ++a)
            {
                const float v = xyValues != nullptr ? xyValues[p * 2 + a] : 0.5f;
                xyVal[p][a] = cfg.xy[p].bipolar ? v * 2.0f - 1.0f : v;
            }

        for (int i = 0; i < kMaxLfo; ++i) if (cfg.lfo[i].used) evalLfo (i, n, host);
        for (int i = 0; i < kMaxEg;  ++i) if (cfg.eg[i].used)  evalEg (i, n, levels);
        for (int i = 0; i < kMaxEf;  ++i) if (cfg.ef[i].used)  evalEf (i, n, levels);
        noteOnEvent = false;
        legatoStart = false;

        // sloty modulujące poziomy innych slotów
        for (int s = 0; s < kMaxSlots; ++s) slotAmount[s] = cfg.slots[s].amount;
        for (int s = 0; s < kMaxSlots; ++s)
        {
            const auto& sl = cfg.slots[s];
            if (sl.used && sl.enabled && sl.tgt.type == TgtType::Slot && juce::isPositiveAndBelow (sl.tgt.index, kMaxSlots))
                slotAmount[sl.tgt.index] += getSourceValue (sl.src) * sl.amount;
        }

        std::fill (offsets.begin(), offsets.end(), 0.0f);
        std::fill (modulated.begin(), modulated.end(), (juce::uint8) 0);
        std::fill (std::begin (srcOffset), std::end (srcOffset), 0.0f);

        for (int s = 0; s < kMaxSlots; ++s)
        {
            const auto& sl = cfg.slots[s];
            if (! sl.used) continue;
            const float v = sl.enabled ? getSourceValue (sl.src) * juce::jlimit (-1.0f, 1.0f, slotAmount[s]) : 0.0f;
            if (sl.tgt.type == TgtType::Param && juce::isPositiveAndBelow (sl.tgt.index, (int) offsets.size()))
            {
                offsets[(size_t) sl.tgt.index] += v;
                modulated[(size_t) sl.tgt.index] |= (juce::uint8) (1u << (int) sl.src.type);
            }
            else if (sl.tgt.type == TgtType::SrcParam)
            {
                if (sl.tgt.src.type == SrcType::Lfo && sl.tgt.srcParam < 4)
                    srcOffset[juce::jlimit (0, kMaxLfo - 1, sl.tgt.src.index) * 4 + sl.tgt.srcParam] += v;
                else if (sl.tgt.src.type == SrcType::Eg)
                    srcOffset[kMaxLfo * 4 + juce::jlimit (0, kMaxEg - 1, sl.tgt.src.index)] += v;
            }
        }
    }
}
