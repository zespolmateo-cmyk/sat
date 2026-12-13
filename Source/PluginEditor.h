#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_opengl/juce_opengl.h>
#include "PluginProcessor.h"
#include "GUI/SatLookAndFeel.h"
#include "GUI/Controls.h"
#include "GUI/BandDisplay.h"
#include "GUI/BandPanel.h"
#include "GUI/ModSection.h"
#include "GUI/AIPanel.h"

class MateoSaturationProAudioProcessorEditor : public juce::AudioProcessorEditor,
                                               public juce::DragAndDropContainer,
                                               private juce::Timer
{
public:
    explicit MateoSaturationProAudioProcessorEditor (MateoSaturationProAudioProcessor&);
    ~MateoSaturationProAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;
    void dragOperationEnded (const juce::DragAndDropTarget::SourceDetails&) override;

    static constexpr int baseW = 1200, baseH = 800;
    void setScale (float s);

    // dla testów / zrzutów ekranu
    void renderFrames (int n);
    msp::UIContext& getContext() { return ctx; }
    void openAIPanelForScreenshot();

private:
    struct Root : public juce::Component
    {
        explicit Root (MateoSaturationProAudioProcessorEditor& e) : ed (e) {}
        void paint (juce::Graphics& g) override { ed.paintRoot (g); }
        MateoSaturationProAudioProcessorEditor& ed;
    };

    void paintRoot (juce::Graphics&);
    void timerCallback() override;
    void showPresetMenu();
    void stepPreset (int d);
    void showSizeMenu();
    void savePresetAs();
    void updateHelpLine();

    MateoSaturationProAudioProcessor& proc;
    msp::SatLookAndFeel lnf;
    msp::UIContext ctx;
    Root root { *this };
    juce::OpenGLContext gl;
    std::unique_ptr<juce::TooltipWindow> tooltips;

    msp::BandDisplay display;
    msp::BandPanel bandPanel;
    msp::ModSection modSection;
    msp::AIPanel aiPanel;

    // nagłówek
    juce::TextButton presetName, presetPrev { "<" }, presetNext { ">" }, undoButton { "UNDO" }, redoButton { "REDO" },
                     abA { "A" }, abB { "B" }, abCopy { "COPY" }, aiButton { "AI" }, helpButton { "?" }, sizeButton { "SIZE" };
    msp::ModKnob cream;

    // dolny pasek
    msp::LedButton midiLearn { "MIDI LEARN", msp::Pal::ok };
    msp::ParamToggle linear, ms, unrestricted, bypass;
    juce::ComboBox hq;
    std::unique_ptr<juce::ComboBoxParameterAttachment> hqAtt;
    msp::DragValue inGain, outGain, mixValue, inPan, outPan;

    juce::String helpText;
    float logoShine = -1.0f, nextShine = 2.0f, scale = 1.0f, aiGlow = 0.0f;
    double lastTime = 0.0;
    juce::Rectangle<int> preFullScreen;
    juce::ComponentBoundsConstrainer constrainer;
};
