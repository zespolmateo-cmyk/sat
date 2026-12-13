#pragma once

#include "Controls.h"
#include "AI/SatAI.h"

namespace msp
{
    class AIPanel : public juce::Component, public Animated
    {
    public:
        explicit AIPanel (UIContext& ctx);
        ~AIPanel() override;

        void paint (juce::Graphics&) override;
        void resized() override;
        void tick (float dt) override;
        void mouseDown (const juce::MouseEvent&) override;
        void open();
        void start();

        std::function<void()> onClose;

    private:
        enum class Stage { Choose, Listening, Thinking, Done, NoSignal };
        void setStage (Stage s);

        UIContext& ctx;
        Stage stage = Stage::Choose;
        int target = SatAI::leadVocal, character = SatAI::cream;
        juce::OwnedArray<juce::TextButton> targetButtons, charButtons;
        juce::TextButton listen, applyUndo, close { "Zamknij" };
        juce::TextEditor explanation;
        float stageTime = 0.0f, appear = 0.0f;
        juce::String resultName;
        struct Node { juce::Point<float> p; float phase; };
        std::vector<Node> nodes;
    };
}
