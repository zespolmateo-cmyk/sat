#include "SatLookAndFeel.h"

namespace msp
{
    using namespace juce;

    SatLookAndFeel::SatLookAndFeel()
    {
        setColour (PopupMenu::backgroundColourId,            Pal::panel);
        setColour (PopupMenu::textColourId,                  Pal::text);
        setColour (PopupMenu::headerTextColourId,            Pal::accent2);
        setColour (PopupMenu::highlightedBackgroundColourId, Pal::accent.darker (0.45f));
        setColour (PopupMenu::highlightedTextColourId,       Colours::white);
        setColour (ComboBox::textColourId,       Pal::text);
        setColour (ComboBox::backgroundColourId, Colour (0xff100d0f));
        setColour (ComboBox::outlineColourId,    Pal::edge);
        setColour (ComboBox::arrowColourId,      Pal::accent);
        setColour (TextButton::buttonColourId,   Pal::panel2);
        setColour (TextButton::buttonOnColourId, Pal::accent.darker (0.3f));
        setColour (TextButton::textColourOffId,  Pal::text);
        setColour (TextButton::textColourOnId,   Colours::white);
        setColour (Label::textColourId, Pal::text);
        setColour (BubbleComponent::backgroundColourId, Pal::panel);
        setColour (BubbleComponent::outlineColourId,    Pal::accent);
        setColour (TooltipWindow::textColourId, Pal::text);
        setColour (TextEditor::backgroundColourId, Colour (0xff100d0f));
        setColour (TextEditor::textColourId, Pal::text);
        setColour (TextEditor::outlineColourId, Pal::edge);
        setColour (TextEditor::focusedOutlineColourId, Pal::accent);
        setColour (AlertWindow::backgroundColourId, Pal::panel);
        setColour (AlertWindow::textColourId, Pal::text);
        setColour (AlertWindow::outlineColourId, Pal::accent);
        setColour (Slider::textBoxTextColourId, Pal::text);
        setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
        setColour (ScrollBar::thumbColourId, Pal::accent.withAlpha (0.6f));
    }

    void SatLookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, Slider& s)
    {
        const auto r = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (2.0f);
        const float R = jmin (r.getWidth(), r.getHeight()) * 0.5f * 0.78f;
        const auto c = r.getCentre();
        const float ang = a0 + pos * (a1 - a0);
        Path track;
        track.addCentredArc (c.x, c.y, R * 1.2f, R * 1.2f, 0.0f, a0, a1, true);
        g.setColour (Colours::black.withAlpha (0.6f));
        g.strokePath (track, PathStrokeType (R * 0.14f, PathStrokeType::curved, PathStrokeType::rounded));
        Path val;
        val.addCentredArc (c.x, c.y, R * 1.2f, R * 1.2f, 0.0f, a0, ang, true);
        g.setColour (Pal::accent);
        g.strokePath (val, PathStrokeType (R * 0.1f, PathStrokeType::curved, PathStrokeType::rounded));
        drawKnob3D (g, c, R, ang, Pal::accent, s.isMouseOverOrDragging());
    }

    void SatLookAndFeel::drawLinearSlider (Graphics& g, int x, int y, int w, int h, float pos, float, float,
                                           Slider::SliderStyle style, Slider& s)
    {
        const auto r = Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
        const bool vertical = style == Slider::LinearVertical || style == Slider::LinearBarVertical;
        const auto accent = s.findColour (Slider::thumbColourId);
        if (vertical)
        {
            const float cx = r.getCentreX();
            auto slot = Rectangle<float> (cx - 2.5f, r.getY() + 4.0f, 5.0f, r.getHeight() - 8.0f);
            g.setColour (Colours::black.withAlpha (0.8f));
            g.fillRoundedRectangle (slot, 2.5f);
            // wypełnienie od środka (bipolarne)
            const float mid = slot.getCentreY();
            g.setColour (accent.withAlpha (0.85f));
            g.fillRect (Rectangle<float> (cx - 1.5f, jmin (mid, pos), 3.0f, std::abs (pos - mid)));
            g.setColour (Colours::white.withAlpha (0.15f));
            for (int i = 0; i <= 4; ++i)
            {
                const float ty = slot.getY() + slot.getHeight() * (float) i / 4.0f;
                g.drawLine (cx - 9.0f, ty, cx - 5.0f, ty, 1.0f);
                g.drawLine (cx + 5.0f, ty, cx + 9.0f, ty, 1.0f);
            }
            // nasadka suwaka 3D
            auto cap = Rectangle<float> (cx - 11.0f, pos - 6.0f, 22.0f, 12.0f);
            g.setColour (Colours::black.withAlpha (0.5f));
            g.fillRoundedRectangle (cap.translated (0.0f, 2.0f), 3.0f);
            ColourGradient cg (Colour (0xffd8d2d0), cap.getX(), cap.getY(), Colour (0xff4a4448), cap.getX(), cap.getBottom(), false);
            g.setGradientFill (cg);
            g.fillRoundedRectangle (cap, 3.0f);
            g.setColour (Colours::black.withAlpha (0.6f));
            g.drawRoundedRectangle (cap, 3.0f, 0.8f);
            g.setColour (accent.brighter (0.4f));
            g.fillRect (cap.withSizeKeepingCentre (cap.getWidth() - 6.0f, 2.0f));
            if (s.isMouseOverOrDragging())
            {
                g.setColour (accent.withAlpha (0.25f));
                g.fillRoundedRectangle (cap.expanded (2.0f), 4.0f);
            }
        }
        else
        {
            const float cy = r.getCentreY();
            auto slot = Rectangle<float> (r.getX() + 4.0f, cy - 2.5f, r.getWidth() - 8.0f, 5.0f);
            g.setColour (Colours::black.withAlpha (0.8f));
            g.fillRoundedRectangle (slot, 2.5f);
            const float mid = s.getMinimum() < 0.0 ? slot.getCentreX() : slot.getX();
            g.setColour (accent.withAlpha (0.85f));
            g.fillRect (Rectangle<float> (jmin (mid, pos), cy - 1.5f, std::abs (pos - mid), 3.0f));
            auto cap = Rectangle<float> (pos - 6.0f, cy - 8.0f, 12.0f, 16.0f);
            ColourGradient cg (Colour (0xffd8d2d0), cap.getX(), cap.getY(), Colour (0xff4a4448), cap.getX(), cap.getBottom(), false);
            g.setGradientFill (cg);
            g.fillRoundedRectangle (cap, 3.0f);
            g.setColour (accent);
            g.fillRect (cap.withSizeKeepingCentre (2.0f, cap.getHeight() - 6.0f));
        }
    }

    void SatLookAndFeel::drawComboBox (Graphics& g, int width, int height, bool down, int, int, int, int, ComboBox& box)
    {
        auto r = Rectangle<float> (0.0f, 0.0f, (float) width, (float) height).reduced (0.5f);
        ColourGradient bg (Colour (0xff221d20), 0.0f, 0.0f, Colour (0xff0e0b0d), 0.0f, (float) height, false);
        g.setGradientFill (bg);
        g.fillRoundedRectangle (r, 4.0f);
        g.setColour (box.hasKeyboardFocus (true) || box.isMouseOver (true) ? Pal::accent.withAlpha (0.8f) : Pal::edge);
        g.drawRoundedRectangle (r, 4.0f, 1.0f);
        g.setColour (Colours::white.withAlpha (0.06f));
        g.drawLine (r.getX() + 4.0f, r.getY() + 1.5f, r.getRight() - 4.0f, r.getY() + 1.5f, 1.0f);
        Path arrow;
        const float ax = (float) width - 12.0f, ay = (float) height * 0.5f;
        arrow.addTriangle (ax - 4.0f, ay - 2.0f, ax + 4.0f, ay - 2.0f, ax, ay + 3.0f);
        g.setColour (box.findColour (ComboBox::arrowColourId).withAlpha (down ? 1.0f : 0.85f));
        g.fillPath (arrow);
    }

    Font SatLookAndFeel::getComboBoxFont (ComboBox& b) { return uiFont (jmin (14.0f, (float) b.getHeight() * 0.55f), true); }

    void SatLookAndFeel::positionComboBoxText (ComboBox& box, Label& label)
    {
        label.setBounds (6, 1, box.getWidth() - 24, box.getHeight() - 2);
        label.setFont (getComboBoxFont (box));
        label.setJustificationType (Justification::centredLeft);
    }

    Font SatLookAndFeel::getPopupMenuFont() { return uiFont (14.5f); }

    void SatLookAndFeel::drawPopupMenuBackground (Graphics& g, int width, int height)
    {
        ColourGradient bg (Pal::panel2, 0.0f, 0.0f, Pal::bg, 0.0f, (float) height, false);
        g.setGradientFill (bg);
        g.fillAll();
        g.setColour (Pal::accent.withAlpha (0.5f));
        g.drawRect (0, 0, width, height, 1);
    }

    void SatLookAndFeel::drawPopupMenuSectionHeader (Graphics& g, const Rectangle<int>& area, const String& name)
    {
        g.setColour (Pal::accent2);
        g.setFont (uiFont (13.0f, true).withExtraKerningFactor (0.08f));
        g.drawText (name.toUpperCase(), area.reduced (12, 0), Justification::bottomLeft, true);
        g.setColour (Pal::accent2.withAlpha (0.25f));
        g.drawLine ((float) area.getX() + 12.0f, (float) area.getBottom() - 1.0f, (float) area.getRight() - 12.0f, (float) area.getBottom() - 1.0f);
    }

    void SatLookAndFeel::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool over, bool down)
    {
        auto r = b.getLocalBounds().toFloat().reduced (1.0f);
        const bool on = b.getToggleState();
        const auto accent = b.findColour (TextButton::buttonOnColourId);
        const float corner = jmin (5.0f, r.getHeight() * 0.3f);

        // wypukły przycisk 3D
        g.setColour (Colours::black.withAlpha (0.55f));
        g.fillRoundedRectangle (r.translated (0.0f, down ? 0.5f : 1.5f), corner);
        auto face = down ? r.translated (0.0f, 1.0f) : r;
        ColourGradient bg (on ? accent.brighter (0.25f) : Colour (0xff3a3337), face.getX(), face.getY(),
                           on ? accent.darker (0.4f) : Colour (0xff17131a), face.getX(), face.getBottom(), false);
        g.setGradientFill (bg);
        g.fillRoundedRectangle (face, corner);
        g.setColour (Colours::white.withAlpha (on ? 0.25f : 0.10f));
        g.drawLine (face.getX() + corner, face.getY() + 1.0f, face.getRight() - corner, face.getY() + 1.0f, 1.0f);
        g.setColour (on ? accent.brighter (0.6f).withAlpha (0.8f) : Colours::black.withAlpha (0.8f));
        g.drawRoundedRectangle (face, corner, 1.0f);
        if (on)
        {
            g.setColour (accent.withAlpha (0.18f));
            g.fillRoundedRectangle (face.expanded (2.0f), corner + 2.0f);
        }
        if (over && ! down)
        {
            g.setColour (Colours::white.withAlpha (0.06f));
            g.fillRoundedRectangle (face, corner);
        }
    }

    void SatLookAndFeel::drawButtonText (Graphics& g, TextButton& b, bool, bool down)
    {
        auto r = b.getLocalBounds().toFloat().translated (0.0f, down ? 1.0f : 0.0f);
        g.setFont (getTextButtonFont (b, b.getHeight()));
        g.setColour (b.findColour (b.getToggleState() ? TextButton::textColourOnId : TextButton::textColourOffId)
                        .withMultipliedAlpha (b.isEnabled() ? 1.0f : 0.4f));
        g.drawFittedText (b.getButtonText(), r.toNearestInt().reduced (3, 1), Justification::centred, 1, 0.8f);
    }

    Font SatLookAndFeel::getTextButtonFont (TextButton&, int h) { return uiFont (jmin (14.0f, (float) h * 0.55f), true); }

    void SatLookAndFeel::drawBubble (Graphics& g, BubbleComponent&, const Point<float>&, const Rectangle<float>& body)
    {
        g.setColour (Colours::black.withAlpha (0.4f));
        g.fillRoundedRectangle (body.translated (0.0f, 2.0f), 5.0f);
        g.setColour (Pal::panel);
        g.fillRoundedRectangle (body, 5.0f);
        g.setColour (Pal::accent);
        g.drawRoundedRectangle (body.reduced (0.5f), 5.0f, 1.0f);
    }

    Font SatLookAndFeel::getSliderPopupFont (Slider&) { return uiFont (14.0f, true); }
    int  SatLookAndFeel::getSliderPopupPlacement (Slider&) { return BubbleComponent::above; }

    void SatLookAndFeel::drawTooltip (Graphics& g, const String& text, int width, int height)
    {
        auto r = Rectangle<float> (0.0f, 0.0f, (float) width, (float) height);
        g.setColour (Pal::panel);
        g.fillRoundedRectangle (r, 5.0f);
        g.setColour (Pal::accent.withAlpha (0.8f));
        g.drawRoundedRectangle (r.reduced (0.5f), 5.0f, 1.0f);
        AttributedString s;
        s.setJustification (Justification::centredLeft);
        s.append (text, uiFont (14.0f), Pal::text);
        TextLayout tl;
        tl.createLayoutWithBalancedLineLengths (s, (float) width - 16.0f);
        tl.draw (g, r.reduced (8.0f, 5.0f));
    }

    Rectangle<int> SatLookAndFeel::getTooltipBounds (const String& tip, Point<int> pos, Rectangle<int> parent)
    {
        AttributedString s;
        s.append (tip, uiFont (14.0f));
        TextLayout tl;
        tl.createLayoutWithBalancedLineLengths (s, 340.0f);
        const int w = (int) tl.getWidth() + 20, h = (int) tl.getHeight() + 12;
        return Rectangle<int> (pos.x > parent.getCentreX() ? pos.x - (w + 12) : pos.x + 12,
                               pos.y > parent.getCentreY() ? pos.y - (h + 8) : pos.y + 18, w, h).constrainedWithin (parent);
    }

    void SatLookAndFeel::drawScrollbar (Graphics& g, ScrollBar&, int x, int y, int w, int h, bool vertical,
                                        int thumbStart, int thumbSize, bool over, bool down)
    {
        auto track = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (1.0f);
        g.setColour (Colours::black.withAlpha (0.4f));
        g.fillRoundedRectangle (track, 3.0f);
        auto thumb = vertical ? Rectangle<float> ((float) x + 1.0f, (float) thumbStart, (float) w - 2.0f, (float) thumbSize)
                              : Rectangle<float> ((float) thumbStart, (float) y + 1.0f, (float) thumbSize, (float) h - 2.0f);
        g.setColour (Pal::accent.withAlpha (down ? 0.9f : over ? 0.75f : 0.5f));
        g.fillRoundedRectangle (thumb.reduced (1.0f), 3.0f);
    }
}
