#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Common/ParamTable.h"
#include "Common/ModState.h"
#include <map>

namespace msp
{
    // Budowniczy presetu fabrycznego: wartości parametrów + drzewo modulacji
    struct PresetBuilder
    {
        std::map<juce::String, float> values;
        juce::ValueTree mod { ModIds::mod };

        PresetBuilder& set (const juce::String& id, float v) { values[id] = v; return *this; }
        PresetBuilder& band (int b, int style, float drive, float mix = 100.0f, float dyn = 0.0f);
        PresetBuilder& tone (int b, float bass, float mid, float treble, float pres);
        PresetBuilder& split (std::initializer_list<float> freqs, int slope = 2);
        SourceId addLfo (int steps, float hz, bool sync = false, int syncIdx = 4, const float* values = nullptr);
        SourceId addEf (int trigger, float attack, float release, bool transient = false);
        SourceId addEg (int trigger, float thr, float a, float d, float s, float r);
        SourceId addXy();
        void connect (SourceId src, const juce::String& paramId, float amount);
    private:
        int nextSlot = 0, nLfo = 0, nEf = 0, nEg = 0, nXy = 0;
    };

    struct FactoryPreset
    {
        juce::String name, category;
        PresetBuilder data;
    };

    struct SectionPreset
    {
        juce::String name;
        juce::ValueTree data;      // BAND: atrybuty parametrów pasma; źródła: węzeł konfiguracji
    };

    class PresetManager
    {
    public:
        PresetManager (juce::AudioProcessorValueTreeState& state, juce::UndoManager* um);

        int getNumFactory() const                     { return factory.size(); }
        const FactoryPreset& getFactory (int i) const { return *factory[i]; }
        juce::StringArray getCategories() const;

        static juce::File getRootFolder();
        static juce::File getUserFolder();
        juce::Array<juce::File> getUserPresets() const;

        void loadFactory (int index);
        bool loadUser (const juce::File& file);
        bool saveUser (const juce::File& file);
        void applyValues (const std::map<juce::String, float>& values, const juce::ValueTree* modTree, bool resetAll);
        void resetToDefault();

        juce::String getCurrentName() const;
        void setCurrentName (const juce::String& name);

        // ---- presety sekcji ---------------------------------------------------------------
        // type: "BAND", "LFO", "EG", "EF", "MIDISRC"
        juce::Array<SectionPreset> getSectionPresets (const juce::String& type) const;
        juce::ValueTree captureBand (int band) const;
        void applyBand (int band, const juce::ValueTree& data);
        bool saveSection (const juce::String& type, const juce::String& name, const juce::ValueTree& data);

        static constexpr const char* fileExtension = ".mspreset";

    private:
        void setParam (const juce::String& id, float realValue);
        void buildFactory();
        juce::AudioProcessorValueTreeState& apvts;
        juce::UndoManager* undo;
        juce::OwnedArray<FactoryPreset> factory;
    };
}
