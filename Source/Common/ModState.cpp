#include "ModState.h"

#ifndef PL
 #define PL(x) juce::String::fromUTF8 (x)
#endif

namespace msp
{
    juce::StringArray syncNames()
    {
        return { "16", "8", "4", "2", "1", "1/2", "1/4", "1/8", "1/16", "1/32", "1/64" };
    }

    juce::StringArray triggerNames()
    {
        return { PL ("Wejście"), "Sidechain", "Pasmo 1", "Pasmo 2", "Pasmo 3", "Pasmo 4", "Pasmo 5", "Pasmo 6", "MIDI" };
    }

    juce::StringArray midiInputNames()
    {
        return { "Velocity", "Pitch Bend", "Mod Wheel", "Aftertouch", "Nuta", "Kontroler CC" };
    }

    juce::StringArray midiCurveNames()
    {
        return { "Liniowa", "Wykładnicza", "Logarytmiczna", "Kwadrat", "Pierwiastek", "Sinus" };
    }

    juce::String encodeSteps (const LfoCfg& c)
    {
        juce::StringArray parts;
        for (int i = 0; i < kMaxSteps; ++i)
            parts.add (juce::String (c.value[i], 4) + ":" + juce::String (c.glide[i], 3) + ":" + juce::String (c.curve[i]) + ":" + (c.random[i] ? "1" : "0"));
        return parts.joinIntoString ("|");
    }

    void decodeSteps (const juce::String& s, LfoCfg& c)
    {
        auto parts = juce::StringArray::fromTokens (s, "|", "");
        for (int i = 0; i < juce::jmin (kMaxSteps, parts.size()); ++i)
        {
            auto f = juce::StringArray::fromTokens (parts[i], ":", "");
            if (f.size() < 4) continue;
            c.value[i]  = juce::jlimit (-1.0f, 1.0f, f[0].getFloatValue());
            c.glide[i]  = juce::jlimit (0.0f, 1.0f, f[1].getFloatValue());
            c.curve[i]  = juce::jlimit (0, 3, f[2].getIntValue());
            c.random[i] = f[3].getIntValue() != 0;
        }
    }

    // ---- zapis / odczyt konfiguracji źródeł ---------------------------------------------------
    void writeLfo (juce::ValueTree& v, const LfoCfg& c, juce::UndoManager* um)
    {
        using namespace ModIds;
        v.setProperty (steps, encodeSteps (c), um);
        v.setProperty (numSteps, c.numSteps, um);
        v.setProperty (sync, c.sync, um);
        v.setProperty (syncIdx, c.syncIndex, um);
        v.setProperty (freq, c.freqHz, um);
        v.setProperty (offset, c.offset, um);
        v.setProperty (balance, c.balance, um);
        v.setProperty (phase, c.phase, um);
        v.setProperty (glide, c.globalGlide, um);
        v.setProperty (midiMode, c.midiMode, um);
        v.setProperty (snap, c.snap, um);
    }

    LfoCfg readLfo (const juce::ValueTree& v)
    {
        using namespace ModIds;
        LfoCfg c;
        c.used = true;
        // domyślnie: sinus 2 kroki
        for (int i = 0; i < kMaxSteps; ++i) { c.value[i] = (i % 2 == 0) ? 1.0f : -1.0f; c.glide[i] = 1.0f; c.curve[i] = curveSine; c.random[i] = false; }
        decodeSteps (v.getProperty (steps).toString(), c);
        c.numSteps    = juce::jlimit (1, kMaxSteps, (int) v.getProperty (numSteps, 2));
        c.sync        = (bool) v.getProperty (sync, false);
        c.syncIndex   = juce::jlimit (0, 10, (int) v.getProperty (syncIdx, 4));
        c.freqHz      = juce::jlimit (0.01f, 50.0f, (float) v.getProperty (freq, 1.0f));
        c.offset      = juce::jlimit (0.5f, 2.0f, (float) v.getProperty (offset, 1.0f));
        c.balance     = juce::jlimit (-1.0f, 1.0f, (float) v.getProperty (balance, 0.0f));
        c.phase       = juce::jlimit (0.0f, 1.0f, (float) v.getProperty (phase, 0.0f));
        c.globalGlide = juce::jlimit (0.0f, 1.0f, (float) v.getProperty (glide, 0.0f));
        c.midiMode    = juce::jlimit (0, 2, (int) v.getProperty (midiMode, 0));
        c.snap        = (bool) v.getProperty (snap, false);
        return c;
    }

    void writeEg (juce::ValueTree& v, const EgCfg& c, juce::UndoManager* um)
    {
        using namespace ModIds;
        v.setProperty (trig, c.trigger, um);   v.setProperty (thr, c.thresholdDb, um);
        v.setProperty (delay, c.delay, um);    v.setProperty (attack, c.attack, um);
        v.setProperty (decay, c.decay, um);    v.setProperty (sustain, c.sustain, um);
        v.setProperty (hold, c.hold, um);      v.setProperty (release, c.release, um);
        v.setProperty (aSlope, c.aSlope, um);  v.setProperty (dSlope, c.dSlope, um);
        v.setProperty (rSlope, c.rSlope, um);  v.setProperty (neutral, c.neutral, um);
    }

    EgCfg readEg (const juce::ValueTree& v)
    {
        using namespace ModIds;
        EgCfg c; c.used = true;
        c.trigger     = juce::jlimit (0, 8, (int) v.getProperty (trig, 0));
        c.thresholdDb = juce::jlimit (-80.0f, 0.0f, (float) v.getProperty (thr, -30.0f));
        c.delay   = juce::jlimit (0.0f, 2.0f,  (float) v.getProperty (delay, 0.0f));
        c.attack  = juce::jlimit (0.0005f, 5.0f, (float) v.getProperty (attack, 0.005f));
        c.decay   = juce::jlimit (0.001f, 5.0f, (float) v.getProperty (decay, 0.2f));
        c.sustain = juce::jlimit (0.0f, 1.0f, (float) v.getProperty (sustain, 0.5f));
        c.hold    = juce::jlimit (0.0f, 5.0f, (float) v.getProperty (hold, 0.0f));
        c.release = juce::jlimit (0.001f, 10.0f, (float) v.getProperty (release, 0.3f));
        c.aSlope  = juce::jlimit (-1.0f, 1.0f, (float) v.getProperty (aSlope, 0.0f));
        c.dSlope  = juce::jlimit (-1.0f, 1.0f, (float) v.getProperty (dSlope, 0.0f));
        c.rSlope  = juce::jlimit (-1.0f, 1.0f, (float) v.getProperty (rSlope, 0.0f));
        c.neutral = (bool) v.getProperty (neutral, false);
        return c;
    }

    void writeEf (juce::ValueTree& v, const EfCfg& c, juce::UndoManager* um)
    {
        using namespace ModIds;
        v.setProperty (trig, c.trigger, um); v.setProperty (attack, c.attack, um);
        v.setProperty (release, c.release, um); v.setProperty (transient, c.transient, um);
    }

    EfCfg readEf (const juce::ValueTree& v)
    {
        using namespace ModIds;
        EfCfg c; c.used = true;
        c.trigger   = juce::jlimit (0, 7, (int) v.getProperty (trig, 0));
        c.attack    = juce::jlimit (0.0005f, 1.0f, (float) v.getProperty (attack, 0.01f));
        c.release   = juce::jlimit (0.005f, 5.0f, (float) v.getProperty (release, 0.15f));
        c.transient = (bool) v.getProperty (transient, false);
        return c;
    }

    void writeMidi (juce::ValueTree& v, const MidiCfg& c, juce::UndoManager* um)
    {
        using namespace ModIds;
        v.setProperty (input, c.input, um); v.setProperty (cc, c.cc, um); v.setProperty (curve, c.curve, um);
    }

    MidiCfg readMidi (const juce::ValueTree& v)
    {
        using namespace ModIds;
        MidiCfg c; c.used = true;
        c.input = juce::jlimit (0, 5, (int) v.getProperty (input, 0));
        c.cc    = juce::jlimit (0, 127, (int) v.getProperty (cc, 1));
        c.curve = juce::jlimit (0, 5, (int) v.getProperty (curve, 0));
        return c;
    }

    ModConfig buildModConfig (const juce::ValueTree& mod, const ParamTable& table)
    {
        using namespace ModIds;
        ModConfig cfg;
        if (! mod.isValid()) return cfg;

        for (auto child : mod)
        {
            const int i = (int) child.getProperty (idx, -1);
            if (child.hasType (lfo)  && juce::isPositiveAndBelow (i, kMaxLfo))  cfg.lfo[i]  = readLfo (child);
            if (child.hasType (eg)   && juce::isPositiveAndBelow (i, kMaxEg))   cfg.eg[i]   = readEg (child);
            if (child.hasType (ef)   && juce::isPositiveAndBelow (i, kMaxEf))   cfg.ef[i]   = readEf (child);
            if (child.hasType (midi) && juce::isPositiveAndBelow (i, kMaxMidi)) cfg.midi[i] = readMidi (child);
            if (child.hasType (xy)   && juce::isPositiveAndBelow (i, kNumXy))
            {
                cfg.xy[i].used    = true;
                cfg.xy[i].slider  = (bool) child.getProperty (slider, false);
                cfg.xy[i].bipolar = (bool) child.getProperty (bipolar, true);
            }
            if (child.hasType (slot) && juce::isPositiveAndBelow (i, kMaxSlots))
            {
                auto& s = cfg.slots[i];
                s.src = SourceId::fromString (child.getProperty (src).toString());
                s.tgt = Target::fromString (child.getProperty (tgt).toString(), table);
                s.amount  = juce::jlimit (-1.0f, 1.0f, (float) child.getProperty (amt, 0.5f));
                s.enabled = (bool) child.getProperty (en, true);
                s.used = s.src.valid() && s.tgt.type != TgtType::None;
            }
        }

        // sloty wskazujące nieistniejące źródła są ignorowane
        for (auto& s : cfg.slots)
        {
            if (! s.used) continue;
            const int k = s.src.index;
            bool ok = false;
            switch (s.src.type)
            {
                case SrcType::Lfo:  ok = cfg.lfo[juce::jlimit (0, kMaxLfo - 1, k)].used; break;
                case SrcType::Eg:   ok = cfg.eg[juce::jlimit (0, kMaxEg - 1, k)].used; break;
                case SrcType::Ef:   ok = cfg.ef[juce::jlimit (0, kMaxEf - 1, k)].used; break;
                case SrcType::Midi: ok = cfg.midi[juce::jlimit (0, kMaxMidi - 1, k)].used; break;
                case SrcType::Xy:   ok = cfg.xy[juce::jlimit (0, kNumXy - 1, k / 2)].used; break;
                case SrcType::None:
                default: break;
            }
            if (! ok) s.used = false;
        }
        return cfg;
    }

    // ---- ModTree --------------------------------------------------------------------------------
    ModTree::ModTree (juce::ValueTree& stateRoot, juce::UndoManager* um) : root (stateRoot), undo (um) {}

    juce::ValueTree ModTree::get() const
    {
        auto m = root.getChildWithName (ModIds::mod);
        if (! m.isValid())
        {
            m = juce::ValueTree (ModIds::mod);
            root.appendChild (m, nullptr);
        }
        return m;
    }

    juce::Identifier ModTree::typeId (SrcType t) const
    {
        switch (t)
        {
            case SrcType::Lfo:  return ModIds::lfo;
            case SrcType::Eg:   return ModIds::eg;
            case SrcType::Ef:   return ModIds::ef;
            case SrcType::Midi: return ModIds::midi;
            case SrcType::Xy:   return ModIds::xy;
            case SrcType::None:
            default:            return {};
        }
    }

    SourceId ModTree::addSource (SrcType type, bool xySlider)
    {
        auto m = get();
        const auto tid = typeId (type);
        const int maxN = type == SrcType::Lfo ? kMaxLfo : type == SrcType::Eg ? kMaxEg : type == SrcType::Ef ? kMaxEf
                       : type == SrcType::Midi ? kMaxMidi : kNumXy;
        for (int i = 0; i < maxN; ++i)
        {
            bool taken = false;
            for (auto c : m) if (c.hasType (tid) && (int) c.getProperty (ModIds::idx) == i) taken = true;
            if (taken) continue;

            juce::ValueTree v (tid);
            v.setProperty (ModIds::idx, i, nullptr);
            switch (type)
            {
                case SrcType::Lfo:  { LfoCfg c; c.numSteps = 2; writeLfo (v, c, nullptr); break; }
                case SrcType::Eg:   writeEg (v, EgCfg{}, nullptr); break;
                case SrcType::Ef:   writeEf (v, EfCfg{}, nullptr); break;
                case SrcType::Midi: writeMidi (v, MidiCfg{}, nullptr); break;
                case SrcType::Xy:   v.setProperty (ModIds::slider, xySlider, nullptr); v.setProperty (ModIds::bipolar, true, nullptr); break;
                case SrcType::None:
                default: break;
            }
            m.appendChild (v, undo);
            return { type, type == SrcType::Xy ? i * 2 : i };
        }
        return {};
    }

    juce::ValueTree ModTree::sourceNode (SourceId id) const
    {
        auto m = get();
        const auto tid = typeId (id.type);
        const int i = id.type == SrcType::Xy ? id.index / 2 : id.index;
        for (auto c : m)
            if (c.hasType (tid) && (int) c.getProperty (ModIds::idx) == i)
                return c;
        return {};
    }

    void ModTree::removeSource (SourceId id)
    {
        auto m = get();
        auto node = sourceNode (id);
        if (! node.isValid()) return;

        // usuń sloty używające tego źródła (dla XY - obu osi) lub modulujące jego parametry
        juce::StringArray names;
        if (id.type == SrcType::Xy) { names.add (SourceId { SrcType::Xy, (id.index / 2) * 2 }.toString()); names.add (SourceId { SrcType::Xy, (id.index / 2) * 2 + 1 }.toString()); }
        else names.add (id.toString());

        for (int k = m.getNumChildren(); --k >= 0;)
        {
            auto c = m.getChild (k);
            if (! c.hasType (ModIds::slot)) continue;
            const auto s = c.getProperty (ModIds::src).toString();
            const auto t = c.getProperty (ModIds::tgt).toString();
            bool kill = names.contains (s);
            for (auto& n : names) if (t.startsWith ("s:" + n + ":")) kill = true;
            if (kill) m.removeChild (c, undo);
        }
        m.removeChild (node, undo);
    }

    juce::Array<SourceId> ModTree::listSources() const
    {
        juce::Array<SourceId> out;
        for (auto c : get())
        {
            const int i = (int) c.getProperty (ModIds::idx, -1);
            if (c.hasType (ModIds::lfo))  out.add ({ SrcType::Lfo, i });
            if (c.hasType (ModIds::eg))   out.add ({ SrcType::Eg, i });
            if (c.hasType (ModIds::ef))   out.add ({ SrcType::Ef, i });
            if (c.hasType (ModIds::midi)) out.add ({ SrcType::Midi, i });
            if (c.hasType (ModIds::xy))   out.add ({ SrcType::Xy, i * 2 });
        }
        return out;
    }

    int ModTree::addSlot (SourceId s, const juce::String& targetString, float amount)
    {
        auto m = get();
        // istniejące połączenie -> tylko zmiana wartości
        for (auto c : m)
            if (c.hasType (ModIds::slot) && c.getProperty (ModIds::src).toString() == s.toString()
                && c.getProperty (ModIds::tgt).toString() == targetString)
            {
                c.setProperty (ModIds::amt, amount, undo);
                return (int) c.getProperty (ModIds::idx);
            }

        for (int i = 0; i < kMaxSlots; ++i)
        {
            bool taken = false;
            for (auto c : m) if (c.hasType (ModIds::slot) && (int) c.getProperty (ModIds::idx) == i) taken = true;
            if (taken) continue;
            juce::ValueTree v (ModIds::slot);
            v.setProperty (ModIds::idx, i, nullptr);
            v.setProperty (ModIds::src, s.toString(), nullptr);
            v.setProperty (ModIds::tgt, targetString, nullptr);
            v.setProperty (ModIds::amt, amount, nullptr);
            v.setProperty (ModIds::en, true, nullptr);
            m.appendChild (v, undo);
            return i;
        }
        return -1;
    }

    juce::ValueTree ModTree::slotNode (int slotIndex) const
    {
        for (auto c : get())
            if (c.hasType (ModIds::slot) && (int) c.getProperty (ModIds::idx) == slotIndex)
                return c;
        return {};
    }

    void ModTree::removeSlot (int slotIndex)
    {
        auto m = get();
        auto node = slotNode (slotIndex);
        if (! node.isValid()) return;
        // sloty modulujące ten slot również znikają
        for (int k = m.getNumChildren(); --k >= 0;)
        {
            auto c = m.getChild (k);
            if (c.hasType (ModIds::slot) && c.getProperty (ModIds::tgt).toString() == "slot:" + juce::String (slotIndex))
                m.removeChild (c, undo);
        }
        m.removeChild (node, undo);
    }

    void ModTree::setSlotAmount (int slotIndex, float amount)
    {
        auto n = slotNode (slotIndex);
        if (n.isValid()) n.setProperty (ModIds::amt, juce::jlimit (-1.0f, 1.0f, amount), undo);
    }

    void ModTree::setSlotEnabled (int slotIndex, bool enabled)
    {
        auto n = slotNode (slotIndex);
        if (n.isValid()) n.setProperty (ModIds::en, enabled, undo);
    }

    juce::Array<int> ModTree::slotsForTarget (const juce::String& t) const
    {
        juce::Array<int> r;
        for (auto c : get())
            if (c.hasType (ModIds::slot) && c.getProperty (ModIds::tgt).toString() == t)
                r.add ((int) c.getProperty (ModIds::idx));
        return r;
    }

    juce::Array<int> ModTree::slotsForSource (SourceId s) const
    {
        juce::Array<int> r;
        for (auto c : get())
        {
            if (! c.hasType (ModIds::slot)) continue;
            const auto sid = SourceId::fromString (c.getProperty (ModIds::src).toString());
            const bool match = s.type == SrcType::Xy ? (sid.type == SrcType::Xy && sid.index / 2 == s.index / 2) : sid == s;
            if (match) r.add ((int) c.getProperty (ModIds::idx));
        }
        return r;
    }

    int ModTree::numSlotsUsed() const
    {
        int n = 0;
        for (auto c : get()) if (c.hasType (ModIds::slot)) ++n;
        return n;
    }

    void ModTree::clear()
    {
        get().removeAllChildren (undo);
    }
}
