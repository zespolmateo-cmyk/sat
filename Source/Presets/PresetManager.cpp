#include "PresetManager.h"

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

        const juce::Identifier presetNameId ("presetName");
        const juce::Identifier midiLearnId ("MIDILEARN");
        const juce::Identifier uiId ("UI");
    }

    // ---- PresetBuilder ---------------------------------------------------------------------------
    PresetBuilder& PresetBuilder::band (int b, int style, float drive, float mix, float dyn)
    {
        set (bandId (b, BP::on), 1.0f);
        set (bandId (b, BP::style), (float) style);
        set (bandId (b, BP::drive), drive);
        set (bandId (b, BP::mix), mix);
        set (bandId (b, BP::dyn), dyn);
        if (values.count (GP::bands) == 0 || values[GP::bands] < (float) (b + 1)) set (GP::bands, (float) (b + 1));
        return *this;
    }

    PresetBuilder& PresetBuilder::tone (int b, float bass, float mid, float treble, float pres)
    {
        set (bandId (b, BP::bass), bass); set (bandId (b, BP::mid), mid);
        set (bandId (b, BP::treble), treble); set (bandId (b, BP::pres), pres);
        return *this;
    }

    PresetBuilder& PresetBuilder::split (std::initializer_list<float> freqs, int slope)
    {
        int x = 0;
        for (auto f : freqs) { set (xoverFreqId (x), f); set (xoverSlopeId (x), (float) slope); ++x; }
        set (GP::bands, (float) (x + 1));
        return *this;
    }

    SourceId PresetBuilder::addLfo (int steps, float hz, bool sync, int syncIdx, const float* vals)
    {
        LfoCfg c;
        c.numSteps = juce::jlimit (1, kMaxSteps, steps);
        for (int i = 0; i < kMaxSteps; ++i) { c.value[i] = vals != nullptr && i < steps ? vals[i] : (i % 2 == 0 ? 1.0f : -1.0f); c.glide[i] = 1.0f; c.curve[i] = curveSine; }
        c.freqHz = hz; c.sync = sync; c.syncIndex = syncIdx;
        juce::ValueTree v (ModIds::lfo);
        v.setProperty (ModIds::idx, nLfo, nullptr);
        writeLfo (v, c, nullptr);
        mod.appendChild (v, nullptr);
        return { SrcType::Lfo, nLfo++ };
    }

    SourceId PresetBuilder::addEf (int trigger, float attack, float release, bool transient)
    {
        EfCfg c; c.trigger = trigger; c.attack = attack; c.release = release; c.transient = transient;
        juce::ValueTree v (ModIds::ef);
        v.setProperty (ModIds::idx, nEf, nullptr);
        writeEf (v, c, nullptr);
        mod.appendChild (v, nullptr);
        return { SrcType::Ef, nEf++ };
    }

    SourceId PresetBuilder::addEg (int trigger, float thr, float a, float d, float s, float r)
    {
        EgCfg c; c.trigger = trigger; c.thresholdDb = thr; c.attack = a; c.decay = d; c.sustain = s; c.release = r;
        juce::ValueTree v (ModIds::eg);
        v.setProperty (ModIds::idx, nEg, nullptr);
        writeEg (v, c, nullptr);
        mod.appendChild (v, nullptr);
        return { SrcType::Eg, nEg++ };
    }

    SourceId PresetBuilder::addXy()
    {
        juce::ValueTree v (ModIds::xy);
        v.setProperty (ModIds::idx, nXy, nullptr);
        v.setProperty (ModIds::slider, false, nullptr);
        v.setProperty (ModIds::bipolar, true, nullptr);
        mod.appendChild (v, nullptr);
        return { SrcType::Xy, 2 * nXy++ };
    }

    void PresetBuilder::connect (SourceId src, const juce::String& paramId, float amount)
    {
        juce::ValueTree v (ModIds::slot);
        v.setProperty (ModIds::idx, nextSlot++, nullptr);
        v.setProperty (ModIds::src, src.toString(), nullptr);
        v.setProperty (ModIds::tgt, "p:" + paramId, nullptr);
        v.setProperty (ModIds::amt, amount, nullptr);
        v.setProperty (ModIds::en, true, nullptr);
        mod.appendChild (v, nullptr);
    }

    // ---- PresetManager -------------------------------------------------------------------------------
    PresetManager::PresetManager (juce::AudioProcessorValueTreeState& state, juce::UndoManager* um)
        : apvts (state), undo (um)
    {
        buildFactory();
    }

    void PresetManager::buildFactory()
    {
        auto add = [this] (const char* cat, const char* name) -> PresetBuilder&
        {
            auto* p = factory.add (new FactoryPreset());
            p->name = PL (name); p->category = PL (cat);
            return p->data;
        };

        // ---------------- Wokale ----------------
        add ("Wokale", "Kremowy Lead Vocal").split ({ 220, 3800 }).band (0, WarmTrafo, 20).band (1, CreamyTube, 45, 100, 10)
            .band (2, SubtleTape, 25, 80).tone (2, 0, 0, 0, 1.5f);
        add ("Wokale", "Rap Vocal Grit").split ({ 300 }).band (0, GentleTrafo, 25).band (1, GentleSat, 55, 100, 15).tone (1, 0, 1, 0, 0);
        add ("Wokale", "Backing Vocals Velvet").band (0, WarmTape, 40).tone (0, 0, 0, -2, 0);
        add ("Wokale", "Vocal Air Exciter").split ({ 6000 }).band (0, SubtleTape, 5).band (1, SubtleTube, 60, 50).tone (1, 0, 0, 0, 2);
        add ("Wokale", "Radio Voice").band (0, USClean, 45).tone (0, -6, 3, -3, 0);

        // ---------------- Perkusja ----------------
        add ("Perkusja", "Drum Bus Glue").split ({ 110, 3000 }).band (0, WarmTrafo, 30, 100, 15).band (1, WarmTape, 45, 100, 30).band (2, CleanTape, 25);
        add ("Perkusja", "Kick Thump").split ({ 120 }).band (0, WarmTube, 55, 100, 25).tone (0, 2, 0, 0, 0).band (1, CleanTape, 15);
        add ("Perkusja", "Snare Crack").split ({ 200, 4000 }).band (0, SubtleTape, 10).band (1, UKCrunch, 40, 60, 40).band (2, SubtleTape, 20).tone (2, 0, 0, 0, 2);
        add ("Perkusja", "Drum Smash").band (0, HeavySat, 70, 55, 50);
        {
            auto& p = add ("Perkusja", "Pumping Drums (EF)");
            p.split ({ 150 }).band (0, WarmTape, 40, 100, 20).band (1, WarmTape, 35, 100, 20);
            const auto ef = p.addEf (trigInput, 0.003f, 0.12f, true);
            p.connect (ef, bandId (1, BP::drive), 0.35f);
        }

        // ---------------- Bas ----------------
        add ("Bas", "Bass Warmth").split ({ 180 }).band (0, CleanTube, 25).band (1, WarmTape, 45);
        add ("Bas", "Bass Growl").split ({ 200 }).band (0, CleanTube, 15).band (1, USCrunch, 55, 60);
        add ("Bas", "Sub Octave Monster").split ({ 250 }).band (0, Breakdown, 40, 50).band (1, GentleSat, 20);

        // ---------------- Mix Bus ----------------
        add ("Mix Bus", "Mix Bus Tape 15").band (0, WarmTape, 30);
        add ("Mix Bus", "Mix Bus 3-Band Glue").split ({ 120, 4200 }).band (0, WarmTape, 30).band (1, WarmTape, 35, 100, 10).band (2, SubtleTape, 20);
        add ("Mix Bus", "Analog Console").band (0, GentleTrafo, 35).tone (0, 0.5f, 0, -0.5f, 0);

        // ---------------- Mastering ----------------
        add ("Mastering", "Mastering Subtle Harmonics").split ({ 100, 5000 }).band (0, SubtleTrafo, 20).band (1, SubtleTape, 25).band (2, SubtleSat, 15)
            .set (GP::linear, 1).set (GP::mix, 70);
        add ("Mastering", "Mastering Warmth").split ({ 200 }).band (0, SubtleTape, 30).band (1, SubtleTape, 15).set (GP::linear, 1).set (GP::mix, 80);
        add ("Mastering", "Loud & Creamy Master").split ({ 120, 6000 }).band (0, CleanTape, 30).band (1, CleanTape, 35, 100, 10).band (2, SubtleTape, 20)
            .set (GP::linear, 1).set (GP::cream, 80);

        // ---------------- Gitary i klawisze ----------------
        add ("Gitary i klawisze", "Clean Guitar Shimmer").split ({ 400 }).band (0, SubtleTrafo, 15).band (1, CleanTube, 40).tone (1, 0, 0, 0, 2);
        add ("Gitary i klawisze", "Crunch Rhythm").band (0, UKCrunch, 50).set (bandId (0, BP::level), 1.5f);
        add ("Gitary i klawisze", "Lead Guitar Scream").band (0, UKLead, 60).tone (0, 0, 2, 0, 0).set (bandId (0, BP::level), 1.5f);
        add ("Gitary i klawisze", "Rhodes Bark").split ({ 300 }).band (0, WarmTube, 25).band (1, CreamyTube, 50, 100, 15);

        // ---------------- Syntezatory ----------------
        add ("Syntezatory", "Synth Thickener").split ({ 150, 2500 }).band (0, GentleTrafo, 30).band (1, CreamyTube, 45).band (2, SubtleTape, 20);
        add ("Syntezatory", "Analog Synth Dirt").band (0, CrunchyAmp, 45, 60).set (bandId (0, BP::level), 3.5f);

        // ---------------- Kreatywne ----------------
        add ("Kreatywne", "Lo-Fi Bitcrush").split ({ 250 }).band (0, WarmTape, 20).band (1, Destroy, 55, 70).tone (1, 0, 0, -4, 0);
        add ("Kreatywne", "Smudged Dreams").band (0, Smudge, 50, 50);
        add ("Kreatywne", "Foldback Metal").band (0, Foldback, 60, 50).set (bandId (0, BP::level), 1.0f);
        add ("Kreatywne", "Rectified Octave").split ({ 400 }).band (0, SubtleTape, 10).band (1, Rectify, 55, 50);

        // ---------------- Modulacja ----------------
        {
            auto& p = add ("Modulacja", "Wobble Drive (LFO 1/4)");
            p.band (0, WarmTape, 40);
            const auto l = p.addLfo (2, 2.0f, true, 6);
            p.connect (l, bandId (0, BP::drive), 0.35f);
        }
        {
            auto& p = add ("Modulacja", "Transient Bite (EG)");
            p.band (0, CleanTube, 30);
            const auto e = p.addEg (trigInput, -24.0f, 0.002f, 0.12f, 0.0f, 0.1f);
            p.connect (e, bandId (0, BP::drive), 0.4f);
        }
        {
            auto& p = add ("Modulacja", "XY Morph Tube/Tape");
            p.split ({ 800 }).band (0, WarmTube, 30).band (1, WarmTape, 30);
            const auto xy = p.addXy();
            p.connect (xy, bandId (0, BP::drive), 0.5f);
            p.connect ({ SrcType::Xy, xy.index + 1 }, bandId (1, BP::drive), 0.5f);
        }
    }

    juce::StringArray PresetManager::getCategories() const
    {
        juce::StringArray c;
        for (auto* p : factory) c.addIfNotAlreadyThere (p->category);
        return c;
    }

    juce::File PresetManager::getRootFolder()
    {
        return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
                   .getChildFile ("Mateo").getChildFile ("Mateo Saturation Pro");
    }

    juce::File PresetManager::getUserFolder() { return getRootFolder().getChildFile ("Presets"); }

    juce::Array<juce::File> PresetManager::getUserPresets() const
    {
        juce::Array<juce::File> files;
        auto folder = getUserFolder();
        if (folder.isDirectory())
            files = folder.findChildFiles (juce::File::findFiles, false, juce::String ("*") + fileExtension);
        struct ByName { static int compareElements (const juce::File& a, const juce::File& b) { return a.getFileName().compareNatural (b.getFileName()); } };
        ByName sorter;
        files.sort (sorter);
        return files;
    }

    void PresetManager::setParam (const juce::String& id, float realValue)
    {
        if (auto* p = apvts.getParameter (id))
        {
            const float n = p->convertTo0to1 (realValue);
            if (std::abs (p->getValue() - n) < 1.0e-6f) return;
            p->beginChangeGesture();
            p->setValueNotifyingHost (n);
            p->endChangeGesture();
        }
    }

    void PresetManager::applyValues (const std::map<juce::String, float>& values, const juce::ValueTree* modTree, bool resetAll)
    {
        const auto& t = ParamTable::get();
        if (undo != nullptr) undo->beginNewTransaction ("Preset");

        for (int i = 0; i < t.size(); ++i)
        {
            const auto& id = t[i].id;
            auto it = values.find (id);
            if (it != values.end()) setParam (id, it->second);
            else if (resetAll && id != GP::inGain && id != GP::outGain && id != GP::bypass && id != GP::hq)
                setParam (id, t[i].def);
        }

        if (modTree != nullptr)
        {
            ModTree mt (apvts.state, undo);
            auto m = mt.get();
            m.removeAllChildren (undo);
            for (auto c : *modTree)
                m.appendChild (c.createCopy(), undo);
        }
    }

    void PresetManager::resetToDefault()
    {
        juce::ValueTree empty (ModIds::mod);
        applyValues ({}, &empty, true);
        setCurrentName ("Default");
    }

    void PresetManager::loadFactory (int index)
    {
        if (! juce::isPositiveAndBelow (index, factory.size())) return;
        const auto& p = *factory[index];
        applyValues (p.data.values, &p.data.mod, true);
        setCurrentName (p.name);
    }

    bool PresetManager::saveUser (const juce::File& file)
    {
        auto state = apvts.copyState();
        state.removeChild (state.getChildWithName (midiLearnId), nullptr);
        state.removeChild (state.getChildWithName (uiId), nullptr);
        state.setProperty (presetNameId, file.getFileNameWithoutExtension(), nullptr);
        auto xml = state.createXml();
        if (xml == nullptr) return false;
        file.getParentDirectory().createDirectory();
        if (! xml->writeTo (file)) return false;
        setCurrentName (file.getFileNameWithoutExtension());
        return true;
    }

    bool PresetManager::loadUser (const juce::File& file)
    {
        auto xml = juce::XmlDocument::parse (file);
        if (xml == nullptr) return false;
        auto tree = juce::ValueTree::fromXml (*xml);
        if (! tree.isValid()) return false;

        std::map<juce::String, float> values;
        const auto& t = ParamTable::get();
        for (auto c : tree)
            if (c.hasType ("PARAM"))
            {
                const auto id = c.getProperty ("id").toString();
                if (t.indexOf (id) >= 0) values[id] = (float) c.getProperty ("value");
            }
        auto mod = tree.getChildWithName (ModIds::mod);
        juce::ValueTree empty (ModIds::mod);
        applyValues (values, mod.isValid() ? &mod : &empty, true);
        setCurrentName (file.getFileNameWithoutExtension());
        return true;
    }

    juce::String PresetManager::getCurrentName() const { return apvts.state.getProperty (presetNameId, "Default").toString(); }
    void PresetManager::setCurrentName (const juce::String& name) { apvts.state.setProperty (presetNameId, name, nullptr); }

    // ---- presety sekcji -------------------------------------------------------------------------------
    juce::ValueTree PresetManager::captureBand (int band) const
    {
        juce::ValueTree v ("BAND");
        for (auto* name : { BP::style, BP::drive, BP::drivePan, BP::mix, BP::fb, BP::fbFreq, BP::dyn, BP::bass, BP::mid, BP::treble, BP::pres, BP::level, BP::levelPan })
            v.setProperty (name, apvts.getRawParameterValue (bandId (band, name))->load(), nullptr);
        return v;
    }

    void PresetManager::applyBand (int band, const juce::ValueTree& data)
    {
        if (undo != nullptr) undo->beginNewTransaction ("Band preset");
        for (int i = 0; i < data.getNumProperties(); ++i)
        {
            const auto name = data.getPropertyName (i).toString();
            setParam (bandId (band, name.toRawUTF8()), (float) data.getProperty (data.getPropertyName (i)));
        }
    }

    juce::Array<SectionPreset> PresetManager::getSectionPresets (const juce::String& type) const
    {
        juce::Array<SectionPreset> out;
        auto addBand = [&] (const char* name, int style, float drive, float mix, float dyn, float fb, float bass, float mid, float treble, float pres)
        {
            juce::ValueTree v ("BAND");
            v.setProperty (BP::style, style, nullptr); v.setProperty (BP::drive, drive, nullptr); v.setProperty (BP::mix, mix, nullptr);
            v.setProperty (BP::dyn, dyn, nullptr); v.setProperty (BP::fb, fb, nullptr);
            v.setProperty (BP::bass, bass, nullptr); v.setProperty (BP::mid, mid, nullptr);
            v.setProperty (BP::treble, treble, nullptr); v.setProperty (BP::pres, pres, nullptr);
            out.add ({ PL (name), v });
        };
        auto addLfo = [&] (const char* name, int steps, std::initializer_list<float> vals, float glide, int curve, bool rnd = false)
        {
            LfoCfg c; c.numSteps = steps;
            int i = 0;
            for (auto v : vals) { if (i < kMaxSteps) c.value[i] = v; ++i; }
            for (int k = 0; k < kMaxSteps; ++k) { c.glide[k] = glide; c.curve[k] = curve; c.random[k] = rnd; }
            juce::ValueTree v (ModIds::lfo);
            writeLfo (v, c, nullptr);
            out.add ({ PL (name), v });
        };

        if (type == "BAND")
        {
            addBand ("Kremowa lampa",         CreamyTube, 45, 100,  0, 0, 0, 0, 0, 0);
            addBand ("Ciepła taśma",          WarmTape,   40, 100,  0, 0, 0.5f, 0, -0.5f, 0);
            addBand ("Gruby transformator",   WarmTrafo,  40, 100,  0, 0, 1.0f, 0, 0, 0);
            addBand ("Punch (dynamika +)",    CleanTape,  35, 100, 40, 0, 0, 0, 0, 0);
            addBand ("Gitara crunch",         UKCrunch,   50, 100,  0, 0, 0, 1, 0, 0);
            addBand ("Rezonans sprzężenia",   GentleSat,  40, 100,  0, 40, 0, 0, 0, 0);
            addBand ("Lo-Fi",                 Destroy,    50,  70,  0, 0, 0, 0, -3, 0);
        }
        else if (type == "LFO")
        {
            addLfo ("Sinus", 2, { 1, -1 }, 1.0f, curveSine);
            addLfo ("Trójkąt", 2, { 1, -1 }, 1.0f, curveLinear);
            addLfo ("Kwadrat", 2, { 1, -1 }, 0.0f, curveLinear);
            addLfo ("Piła w górę", 8, { -1.0f, -0.714f, -0.429f, -0.143f, 0.143f, 0.429f, 0.714f, 1.0f }, 1.0f, curveLinear);
            addLfo ("Bramka 3+1", 4, { 1, 1, 1, -1 }, 0.1f, curveLinear);
            addLfo ("Sample & Hold", 8, { 0, 0, 0, 0, 0, 0, 0, 0 }, 0.0f, curveLinear, true);
            addLfo ("Losowy gładki", 8, { 0, 0, 0, 0, 0, 0, 0, 0 }, 1.0f, curveSine, true);
        }
        else if (type == "EG")
        {
            auto addEgP = [&] (const char* name, float a, float d, float s, float r, float thr)
            {
                EgCfg c; c.attack = a; c.decay = d; c.sustain = s; c.release = r; c.thresholdDb = thr;
                juce::ValueTree v (ModIds::eg); writeEg (v, c, nullptr); out.add ({ PL (name), v });
            };
            addEgP ("Szybki atak (transjent)", 0.002f, 0.12f, 0.0f, 0.10f, -24.0f);
            addEgP ("Wolne narastanie",        0.40f,  0.50f, 0.8f, 0.60f, -30.0f);
            addEgP ("Pompowanie",              0.01f,  0.25f, 0.2f, 0.30f, -20.0f);
        }
        else if (type == "EF")
        {
            auto addEfP = [&] (const char* name, float a, float r, bool tr)
            {
                EfCfg c; c.attack = a; c.release = r; c.transient = tr;
                juce::ValueTree v (ModIds::ef); writeEf (v, c, nullptr); out.add ({ PL (name), v });
            };
            addEfP ("Gładki follower", 0.02f, 0.25f, false);
            addEfP ("Transjenty",      0.002f, 0.08f, true);
            addEfP ("Wolny (makro)",   0.15f, 1.2f, false);
        }
        else if (type == "MIDISRC")
        {
            auto addMi = [&] (const char* name, int input, int cc, int curve)
            {
                MidiCfg c; c.input = input; c.cc = cc; c.curve = curve;
                juce::ValueTree v (ModIds::midi); writeMidi (v, c, nullptr); out.add ({ PL (name), v });
            };
            addMi ("Velocity", miVelocity, 1, mcLinear);
            addMi ("Mod Wheel", miModWheel, 1, mcLinear);
            addMi ("Pitch Bend", miPitchBend, 1, mcLinear);
            addMi ("Ekspresja CC11", miController, 11, mcExp);
        }

        // presety użytkownika
        auto folder = getRootFolder().getChildFile ("Sections").getChildFile (type);
        if (folder.isDirectory())
            for (auto& f : folder.findChildFiles (juce::File::findFiles, false, "*.xml"))
                if (auto xml = juce::XmlDocument::parse (f))
                    out.add ({ "* " + f.getFileNameWithoutExtension(), juce::ValueTree::fromXml (*xml) });
        return out;
    }

    bool PresetManager::saveSection (const juce::String& type, const juce::String& name, const juce::ValueTree& data)
    {
        auto folder = getRootFolder().getChildFile ("Sections").getChildFile (type);
        folder.createDirectory();
        auto copy = data.createCopy();
        copy.removeProperty (ModIds::idx, nullptr);
        if (auto xml = copy.createXml())
            return xml->writeTo (folder.getChildFile (juce::File::createLegalFileName (name) + ".xml"));
        return false;
    }
}
