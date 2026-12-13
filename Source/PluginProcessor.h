#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

#include "Common/Params.h"
#include "Common/ParamTable.h"
#include "Common/ModState.h"
#include "DSP/SatEngine.h"
#include "AI/AIAnalyzer.h"
#include "AI/SatAI.h"
#include "Presets/PresetManager.h"

class MateoSaturationProAudioProcessor : public juce::AudioProcessor,
                                         private juce::ValueTree::Listener,
                                         private juce::AudioProcessorListener,
                                         private juce::Timer
{
public:
    MateoSaturationProAudioProcessor();
    ~MateoSaturationProAudioProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;

    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override  { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.1; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    juce::AudioProcessorParameter* getBypassParameter() const override { return bypassParam; }

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // ---- dla GUI -------------------------------------------------------------------------------
    const msp::ParamTable& table;
    juce::UndoManager undoManager { 30000, 60 };
    juce::AudioProcessorValueTreeState apvts;
    msp::ModTree modTree;
    msp::PresetManager presets;
    msp::SatEngine engine;
    msp::AIAnalyzer analyzer;

    juce::RangedAudioParameter* param (int index) const { return params[(size_t) index]; }
    float getBaseNorm (int index) const { return params[(size_t) index]->getValue(); }
    float getReal (int index) const     { return table.toReal (index, getBaseNorm (index)); }
    void  setReal (int index, float real);            // z gestem (dla GUI)
    double getSampleRateSafe() const { return currentRate; }

    // AI w tle
    void launchAI (msp::AnalysisResult result, int target, int character);
    bool isAIThinking() const noexcept   { return aiThinking.load(); }
    float getAIProgress() const noexcept { return aiProgress.load(); }
    bool takeAISuggestion (msp::SatAI::Suggestion& out);
    void applyAISuggestion (const msp::SatAI::Suggestion& s);
    void undoAI();
    bool canUndoAI() const { return aiBackup.isValid(); }

    // A / B
    void selectAB (int slot);                 // 0 = A, 1 = B
    void copyAB();                            // kopiuj bieżący do drugiego
    int  getABSlot() const noexcept { return abSlot; }

    // MIDI learn
    void setMidiLearnTarget (int paramIndex) { learnTarget.store (paramIndex); }
    int  getMidiLearnTarget() const          { return learnTarget.load(); }
    void clearMidiLearn (int paramIndex);
    void clearAllMidiLearn();
    int  getMidiCCFor (int paramIndex) const;
    std::atomic<bool> midiLearnMode { false };

    // drag & drop modulacji: źródło przeciągane z panelu
    std::atomic<int> uiSize { 1 };            // 0 = S, 1 = M, 2 = L, 3 = XL
    bool getGpuEnabled() const { return (bool) apvts.state.getChildWithName ("UI").getProperty ("gpu", defaultGpu()); }
    void setGpuEnabled (bool on);
    static bool defaultGpu();
    void setUiSize (int s);

    std::atomic<bool> sidechainActive { false };

private:
    void timerCallback() override;
    void valueTreeChildAdded (juce::ValueTree&, juce::ValueTree&) override        { modDirty = true; }
    void valueTreeChildRemoved (juce::ValueTree&, juce::ValueTree&, int) override { modDirty = true; }
    void valueTreePropertyChanged (juce::ValueTree& t, const juce::Identifier&) override { if (! t.hasType ("PARAM")) modDirty = true; }
    void valueTreeRedirected (juce::ValueTree&) override                           { modDirty = true; }

    void audioProcessorParameterChanged (juce::AudioProcessor*, int, float) override {}
    void audioProcessorChanged (juce::AudioProcessor*, const juce::AudioProcessorListener::ChangeDetails&) override {}
    void audioProcessorParameterChangeGestureBegin (juce::AudioProcessor*, int) override { undoManager.beginNewTransaction(); }

    void rebuildModConfig();
    void updateLinearPhaseFilters (bool force);
    void writeMidiLearnToState();
    void readMidiLearnFromState();

    std::vector<juce::RangedAudioParameter*> params;
    std::vector<float> baseNorm;
    juce::AudioProcessorParameter* bypassParam = nullptr;
    double currentRate = 48000.0;
    std::atomic<bool> prepared { false };

    // modulacja: konfiguracja przekazywana do wątku audio
    juce::SpinLock modLock;
    msp::ModConfig pendingMod;
    std::atomic<bool> modPending { false };
    bool modDirty = true;

    float lastXoverFreq[msp::kMaxXovers] {};
    int   lastXoverSlope[msp::kMaxXovers] {};
    bool  lastLinear = false;

    // MIDI learn
    std::atomic<int> ccToParam[128];
    std::atomic<int> learnTarget { -1 };
    juce::AbstractFifo ccFifo { 512 };
    std::array<std::pair<int, float>, 512> ccEvents {};   // (parametr lub -2-cc dla nauki, wartość)

    // AI
    juce::ThreadPool aiPool { juce::ThreadPoolOptions{}.withNumberOfThreads (1).withThreadName ("Mateo Saturation AI") };
    juce::CriticalSection aiLock;
    msp::SatAI::Suggestion aiSuggestion;
    std::atomic<bool> aiThinking { false }, aiReady { false };
    std::atomic<float> aiProgress { 0.0f };
    juce::ValueTree aiBackup;

    // A/B
    juce::ValueTree abState[2];
    int abSlot = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MateoSaturationProAudioProcessor)
};
