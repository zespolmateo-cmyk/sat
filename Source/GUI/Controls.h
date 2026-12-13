#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Theme.h"
#include "DSP/ModEngine.h"

class MateoSaturationProAudioProcessor;

namespace msp
{
    struct Animated
    {
        virtual ~Animated() = default;
        virtual void tick (float dt) = 0;
    };

    // Wspólny stan interfejsu
    struct UIContext
    {
        explicit UIContext (MateoSaturationProAudioProcessor& p) : proc (p) {}

        MateoSaturationProAudioProcessor& proc;
        int selectedBand = 0;
        float time = 0.0f;                         // zegar animacji (s)
        bool draggingSource = false;               // trwa przeciąganie źródła modulacji
        SourceId dragSource;

        std::vector<Animated*> animated;
        void addAnimated (Animated* a)    { animated.push_back (a); }
        void removeAnimated (Animated* a) { animated.erase (std::remove (animated.begin(), animated.end(), a), animated.end()); }

        juce::ChangeBroadcaster modChanged, selectionChanged;
        std::function<void (juce::Component*, const juce::String& target)> openSlotPanel;
        std::function<void (int)> selectBand;
    };

    // ---- pokrętło parametru z wizualizacją modulacji i drag & drop --------------------------
    class ModKnob : public juce::Slider, public juce::DragAndDropTarget, public Animated, private juce::ChangeListener
    {
    public:
        ModKnob (UIContext& ctx, int paramIndex, const juce::String& label, juce::Colour accent, bool big = false);
        ~ModKnob() override;

        void setParamIndex (int idx);
        int getParamIndex() const { return param; }
        void setAccent (juce::Colour c) { accent = c; repaint(); }
        void setHelp (const juce::String& h) { help = h; }
        void setLabelText (const juce::String& l) { label = l; repaint(); }
        void setShowValue (bool s) { showValue = s; }

        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseEnter (const juce::MouseEvent&) override { repaint(); }
        void mouseExit (const juce::MouseEvent&) override  { repaint(); }
        juce::String getTooltip() override;
        void tick (float dt) override;

        bool isInterestedInDragSource (const SourceDetails&) override;
        void itemDragEnter (const SourceDetails&) override { dropHover = true; repaint(); }
        void itemDragExit (const SourceDetails&) override  { dropHover = false; repaint(); }
        void itemDropped (const SourceDetails&) override;

        juce::Rectangle<float> knobArea() const;

    private:
        void changeListenerCallback (juce::ChangeBroadcaster*) override { refreshMod(); }
        void refreshMod();
        void showMenu();

        UIContext& ctx;
        int param = -1;
        juce::String label, help;
        juce::Colour accent;
        bool big, showValue = true, dropHover = false;
        std::unique_ptr<juce::SliderParameterAttachment> att;

        struct Arc { float amount; int srcType; int slot; bool enabled; };
        juce::Array<Arc> arcs;
        float shownMod = -1.0f, pulse = 0.0f;
        int learnBlink = 0;
    };

    // ---- pokrętło właściwości ValueTree (ustawienia źródeł modulacji) -------------------------
    class TreeKnob : public juce::Slider, public juce::DragAndDropTarget, private juce::ValueTree::Listener
    {
    public:
        TreeKnob (UIContext& ctx, const juce::String& label, juce::NormalisableRange<double> range, double def,
                  std::function<juce::String (double)> fmt);
        ~TreeKnob() override;

        void bind (juce::ValueTree node, const juce::Identifier& prop, const juce::String& modTarget = {});
        void paint (juce::Graphics&) override;
        void valueChanged() override;
        juce::String getTooltip() override { return help; }
        void setHelp (const juce::String& h) { help = h; }
        void setAccent (juce::Colour c) { accent = c; }

        bool isInterestedInDragSource (const SourceDetails&) override;
        void itemDragEnter (const SourceDetails&) override { dropHover = true; repaint(); }
        void itemDragExit (const SourceDetails&) override  { dropHover = false; repaint(); }
        void itemDropped (const SourceDetails&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void startedDragging() override;

    private:
        void valueTreePropertyChanged (juce::ValueTree&, const juce::Identifier&) override;
        UIContext& ctx;
        juce::String label, help, target;
        juce::ValueTree node;
        juce::Identifier prop;
        std::function<juce::String (double)> format;
        juce::Colour accent { Pal::accent };
        bool updating = false, dropHover = false;
        double def;
    };

    // ---- przycisk z diodą --------------------------------------------------------------------------
    class LedButton : public juce::TextButton
    {
    public:
        LedButton (const juce::String& buttonText, juce::Colour led = Pal::accent) : juce::TextButton (buttonText), ledColour (led)
        {
            setClickingTogglesState (true);
            setColour (juce::TextButton::buttonOnColourId, led.darker (0.5f));
        }
        void paintButton (juce::Graphics& g, bool over, bool down) override;
    private:
        juce::Colour ledColour;
    };

    // ---- wartość przeciągana myszą (pasek dolny) ---------------------------------------------------
    class DragValue : public juce::Slider
    {
    public:
        DragValue (UIContext& ctx, int paramIndex, const juce::String& label);
        void paint (juce::Graphics&) override;
        juce::String getTooltip() override { return help; }
        void setHelp (const juce::String& h) { help = h; }
    private:
        UIContext& ctx;
        int param;
        juce::String label, help;
        std::unique_ptr<juce::SliderParameterAttachment> att;
    };

    // ---- przycisk przełączający parametr bool ----------------------------------------------------
    class ParamToggle : public LedButton
    {
    public:
        ParamToggle (UIContext& ctx, int paramIndex, const juce::String& buttonText, juce::Colour led = Pal::accent);
        void setParamIndex (int idx);
        juce::String getTooltip() override { return help; }
        void setHelp (const juce::String& h) { help = h; }
    private:
        UIContext& ctx;
        std::unique_ptr<juce::ButtonParameterAttachment> att;
        juce::String help;
    };
}
