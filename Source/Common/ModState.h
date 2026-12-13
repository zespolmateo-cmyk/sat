#pragma once

#include <juce_data_structures/juce_data_structures.h>
#include "DSP/ModEngine.h"
#include "Common/ParamTable.h"

namespace msp
{
    // Stan modulacji przechowywany w ValueTree "MOD" (cofanie/ponawianie, zapis w presetach).
    // Wszystkie funkcje - wątek GUI.
    namespace ModIds
    {
        static const juce::Identifier mod ("MOD"), lfo ("LFO"), eg ("EG"), ef ("EF"), midi ("MIDISRC"), xy ("XY"), slot ("SLOT");
        static const juce::Identifier idx ("idx"), src ("src"), tgt ("tgt"), amt ("amt"), en ("en");
        static const juce::Identifier steps ("steps"), numSteps ("numSteps"), sync ("sync"), syncIdx ("syncIdx"), freq ("freq"),
                                      offset ("offset"), balance ("balance"), phase ("phase"), glide ("glide"),
                                      midiMode ("midiMode"), snap ("snap");
        static const juce::Identifier trig ("trig"), thr ("thr"), delay ("delay"), attack ("attack"), decay ("decay"),
                                      sustain ("sustain"), hold ("hold"), release ("release"), aSlope ("aSlope"),
                                      dSlope ("dSlope"), rSlope ("rSlope"), neutral ("neutral"), transient ("transient");
        static const juce::Identifier input ("input"), cc ("cc"), curve ("curve"), slider ("slider"), bipolar ("bipolar");
    }

    juce::StringArray syncNames();          // "16", "8", ... "1/64"
    juce::StringArray triggerNames();       // Wejście, Sidechain, Pasmo 1..6, MIDI
    juce::StringArray midiInputNames();
    juce::StringArray midiCurveNames();

    juce::String encodeSteps (const LfoCfg& c);
    void decodeSteps (const juce::String& s, LfoCfg& c);

    void writeLfo (juce::ValueTree& v, const LfoCfg& c, juce::UndoManager* um);
    void writeEg  (juce::ValueTree& v, const EgCfg& c,  juce::UndoManager* um);
    void writeEf  (juce::ValueTree& v, const EfCfg& c,  juce::UndoManager* um);
    void writeMidi(juce::ValueTree& v, const MidiCfg& c, juce::UndoManager* um);
    LfoCfg  readLfo  (const juce::ValueTree& v);
    EgCfg   readEg   (const juce::ValueTree& v);
    EfCfg   readEf   (const juce::ValueTree& v);
    MidiCfg readMidi (const juce::ValueTree& v);

    ModConfig buildModConfig (const juce::ValueTree& mod, const ParamTable& table);

    class ModTree
    {
    public:
        ModTree (juce::ValueTree& stateRoot, juce::UndoManager* um);

        juce::ValueTree get() const;               // węzeł MOD (tworzony w razie potrzeby)

        // źródła
        SourceId addSource (SrcType type, bool xySlider = false);         // zwraca nieprawidłowe, gdy brak miejsca
        void removeSource (SourceId id);
        juce::ValueTree sourceNode (SourceId id) const;                    // dla XY: węzeł pada
        juce::Array<SourceId> listSources() const;                         // w kolejności dodania (XY: oś X, ew. Y)

        // sloty
        int  addSlot (SourceId src, const juce::String& targetString, float amount);
        void removeSlot (int slotIndex);
        void setSlotAmount (int slotIndex, float amount);
        void setSlotEnabled (int slotIndex, bool enabled);
        juce::ValueTree slotNode (int slotIndex) const;
        juce::Array<int> slotsForTarget (const juce::String& targetString) const;
        juce::Array<int> slotsForSource (SourceId src) const;
        int  numSlotsUsed() const;

        void clear();

    private:
        juce::Identifier typeId (SrcType t) const;
        juce::ValueTree& root;
        juce::UndoManager* undo;
    };
}
