#pragma once

#include "Controls.h"
#include "Common/ModState.h"

namespace msp
{
    juce::String targetDisplayName (UIContext& ctx, const juce::String& target);

    // ---- panel slotów modulacji (dla parametru lub źródła) ------------------------------------
    class SlotPanel : public juce::Component, private juce::ValueTree::Listener, private juce::AsyncUpdater
    {
    public:
        SlotPanel (UIContext& ctx, const juce::String& target, SourceId source);
        ~SlotPanel() override;
        void paint (juce::Graphics&) override;
        void resized() override;

    private:
        struct Row : public juce::Component, public juce::DragAndDropTarget
        {
            Row (SlotPanel& owner, int slot);
            void paint (juce::Graphics&) override;
            void resized() override;
            bool isInterestedInDragSource (const SourceDetails& d) override { return d.description.toString().startsWith ("src:"); }
            void itemDropped (const SourceDetails& d) override;
            SlotPanel& owner;
            int slot;
            juce::Slider amount;
            LedButton enabled { "" };
            juce::TextButton remove { "X" };
            juce::String title;
            juce::Colour colour;
        };
        void rebuild();
        void handleAsyncUpdate() override { rebuild(); }
        void valueTreeChildAdded (juce::ValueTree&, juce::ValueTree&) override { triggerAsyncUpdate(); }
        void valueTreeChildRemoved (juce::ValueTree&, juce::ValueTree&, int) override { triggerAsyncUpdate(); }

        UIContext& ctx;
        juce::String target;
        SourceId source;
        juce::OwnedArray<Row> rows;
        juce::ValueTree modNode;
    };

    // ---- kafelek źródła modulacji -----------------------------------------------------------------
    class SourceTile : public juce::Component, public Animated, public juce::TooltipClient
    {
    public:
        SourceTile (UIContext& ctx, SourceId id);
        ~SourceTile() override;
        SourceId getId() const { return id; }

        void paint (juce::Graphics&) override;
        void resized() override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseMove (const juce::MouseEvent&) override;
        void tick (float dt) override;
        juce::String getTooltip() override;

        static constexpr int width = 244;

    protected:
        virtual void layoutBody (juce::Rectangle<int>) {}
        virtual void paintBody (juce::Graphics&, juce::Rectangle<float>) {}
        juce::ValueTree node() const;
        juce::String typeKey() const;
        juce::Rectangle<float> handleArea (int which) const;     // 0 = główny, 1 = oś Y
        void startSourceDrag (SourceId src);
        void showMenu();
        float value (SourceId s) const;

        UIContext& ctx;
        SourceId id;
        juce::TextButton menuButton { "..." };
        juce::Rectangle<int> body;
        float pulse = 0.0f;
        bool dragStarted = false;
        int hoverHandle = -1;
    };

    class ModSection : public juce::Component, private juce::ValueTree::Listener, private juce::AsyncUpdater
    {
    public:
        explicit ModSection (UIContext& ctx);
        ~ModSection() override;
        void paint (juce::Graphics&) override;
        void resized() override;
        void rebuild();

    private:
        void handleAsyncUpdate() override;
        void valueTreeChildAdded (juce::ValueTree& p, juce::ValueTree&) override        { if (isMod (p)) triggerAsyncUpdate(); }
        void valueTreeChildRemoved (juce::ValueTree& p, juce::ValueTree&, int) override { if (isMod (p)) triggerAsyncUpdate(); }
        void valueTreePropertyChanged (juce::ValueTree& t, const juce::Identifier&) override
        {
            if (t.hasType (ModIds::slot)) { slotsChanged = true; triggerAsyncUpdate(); }
        }
        void valueTreeRedirected (juce::ValueTree&) override { triggerAsyncUpdate(); }
        static bool isMod (const juce::ValueTree& t) { return t.hasType (ModIds::mod) || t.getParent().hasType (ModIds::mod); }
        void showAddMenu();

        UIContext& ctx;
        juce::TextButton addButton;
        juce::Viewport viewport;
        juce::Component strip;
        juce::OwnedArray<SourceTile> tiles;
        bool slotsChanged = false;
        juce::String lastSignature;
    };
}
