#pragma once

#include "Controls.h"

namespace msp
{
    class BandPanel : public juce::Component, public Animated, private juce::ChangeListener
    {
    public:
        explicit BandPanel (UIContext& ctx);
        ~BandPanel() override;

        void paint (juce::Graphics&) override;
        void paintOverChildren (juce::Graphics&) override;
        void resized() override;
        void tick (float dt) override;

    private:
        void changeListenerCallback (juce::ChangeBroadcaster*) override;
        void attachBand (int band);
        void showStyleMenu();
        void showPresetMenu();
        void stepStyle (int delta);

        UIContext& ctx;
        int band = 0;
        juce::Component content;
        ParamToggle power;
        juce::TextButton styleButton, prevStyle { "<" }, nextStyle { ">" }, presetButton { "Presety" }, removeButton { "X" };
        ModKnob mix, feedback, fbFreq, dynamics, drive, drivePan, bass, mid, treble, pres, level, levelPan;
        float slide = 0.0f, glow = 0.0f;
    };
}
