#include "Controls.h"
#include "PluginProcessor.h"

namespace msp
{
    using namespace juce;

    static constexpr float kA0 = -2.35f, kA1 = 2.35f;

    // =========================================================================================
    ModKnob::ModKnob (UIContext& c, int paramIndex, const String& l, Colour a, bool isBig)
        : ctx (c), label (l), accent (a), big (isBig)
    {
        setSliderStyle (Slider::RotaryVerticalDrag);
        setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
        setRotaryParameters (kA0, kA1, true);
        setMouseDragSensitivity (big ? 260 : 200);
        setVelocityModeParameters (0.6, 1, 0.0, true, ModifierKeys::shiftModifier);
        setParamIndex (paramIndex);
        ctx.addAnimated (this);
        ctx.modChanged.addChangeListener (this);
    }

    ModKnob::~ModKnob()
    {
        ctx.modChanged.removeChangeListener (this);
        ctx.removeAnimated (this);
    }

    void ModKnob::setParamIndex (int idx)
    {
        if (idx == param && att != nullptr) return;
        att.reset();
        param = idx;
        if (param >= 0)
        {
            auto* p = ctx.proc.param (param);
            att = std::make_unique<SliderParameterAttachment> (*p, *this, &ctx.proc.undoManager);
            const auto& spec = ctx.proc.table[param];
            setDoubleClickReturnValue (true, spec.def);
        }
        refreshMod();
        repaint();
    }

    void ModKnob::refreshMod()
    {
        arcs.clear();
        if (param < 0) return;
        const String tgt = "p:" + ctx.proc.table[param].id;
        for (int s : ctx.proc.modTree.slotsForTarget (tgt))
        {
            auto n = ctx.proc.modTree.slotNode (s);
            arcs.add ({ (float) n.getProperty (ModIds::amt, 0.0f),
                        (int) SourceId::fromString (n.getProperty (ModIds::src).toString()).type, s,
                        (bool) n.getProperty (ModIds::en, true) });
        }
        repaint();
    }

    Rectangle<float> ModKnob::knobArea() const
    {
        auto r = getLocalBounds().toFloat();
        r.removeFromTop (14.0f);
        if (showValue) r.removeFromBottom (14.0f);
        const float s = jmin (r.getWidth(), r.getHeight());
        return r.withSizeKeepingCentre (s, s);
    }

    void ModKnob::paint (Graphics& g)
    {
        if (param < 0) return;
        const auto& t = ctx.proc.table;
        const auto& spec = t[param];
        auto all = getLocalBounds().toFloat();
        const auto ka = knobArea();
        const auto c = ka.getCentre();
        const float R = ka.getWidth() * 0.5f * 0.70f;
        const float norm = (float) valueToProportionOfLength (getValue());
        const float ang = kA0 + norm * (kA1 - kA0);
        const bool bipolar = spec.range.start < 0.0f && spec.range.end > 0.0f && spec.unit != Unit::Db;
        const float zeroN = bipolar ? spec.range.convertTo0to1 (0.0f) : 0.0f;
        const bool hover = isMouseOverOrDragging();

        // etykieta
        g.setFont (uiFont (big ? 13.0f : 11.5f, true).withExtraKerningFactor (0.06f));
        g.setColour (hover ? Pal::text : Pal::textDim);
        g.drawText (label, all.removeFromTop (14.0f), Justification::centred, false);

        // podświetlenie celu przeciągania modulacji
        if ((ctx.draggingSource && spec.modulatable) || dropHover)
        {
            const float p = 0.5f + 0.5f * std::sin (ctx.time * 7.0f);
            const auto sc = Pal::source ((int) ctx.dragSource.type);
            g.setColour (sc.withAlpha (dropHover ? 0.25f : 0.07f + 0.08f * p));
            g.fillEllipse (ka.reduced (1.0f));
            g.setColour (sc.withAlpha (dropHover ? 0.95f : 0.45f + 0.4f * p));
            Path dash;
            const float rr = ka.getWidth() * 0.5f - 2.0f;
            for (int k = 0; k < 12; ++k)
            {
                const float a = (float) k / 12.0f * MathConstants<float>::twoPi + ctx.time * 1.5f;
                dash.addCentredArc (ka.getCentreX(), ka.getCentreY(), rr, rr, 0.0f, a, a + 0.32f, true);
            }
            g.strokePath (dash, PathStrokeType (dropHover ? 3.0f : 2.2f, PathStrokeType::curved, PathStrokeType::rounded));
        }

        // tor wartości
        const float tr = R * 1.24f;
        Path track;
        track.addCentredArc (c.x, c.y, tr, tr, 0.0f, kA0, kA1, true);
        g.setColour (Colours::black.withAlpha (0.65f));
        g.strokePath (track, PathStrokeType (R * 0.17f, PathStrokeType::curved, PathStrokeType::rounded));

        const float a0 = kA0 + zeroN * (kA1 - kA0);
        Path val;
        val.addCentredArc (c.x, c.y, tr, tr, 0.0f, jmin (a0, ang), jmax (a0, ang), true);
        g.setColour (accent.withAlpha (0.25f));
        g.strokePath (val, PathStrokeType (R * 0.24f, PathStrokeType::curved, PathStrokeType::rounded));
        g.setColour (accent);
        g.strokePath (val, PathStrokeType (R * 0.10f, PathStrokeType::curved, PathStrokeType::rounded));

        // zakresy modulacji
        float ringR = tr + R * 0.22f;
        for (auto& a : arcs)
        {
            const float e = jlimit (0.0f, 1.0f, norm + a.amount);
            Path m;
            m.addCentredArc (c.x, c.y, ringR, ringR, 0.0f, jmin (ang, kA0 + e * (kA1 - kA0)), jmax (ang, kA0 + e * (kA1 - kA0)), true);
            g.setColour (Pal::source (a.srcType).withAlpha (a.enabled ? 0.9f : 0.3f));
            g.strokePath (m, PathStrokeType (R * 0.07f, PathStrokeType::curved, PathStrokeType::rounded));
            ringR += R * 0.1f;
        }

        // aktualna (zmodulowana) wartość - świecący punkt
        if (! arcs.isEmpty())
        {
            const float mn = ctx.proc.engine.modNorm[(size_t) param].load (std::memory_order_relaxed);
            const auto d = angleDir (kA0 + mn * (kA1 - kA0));
            const auto p = c + d * tr;
            const auto sc = Pal::source (arcs.getFirst().srcType);
            g.setColour (sc.withAlpha (0.3f));
            g.fillEllipse (p.x - R * 0.2f, p.y - R * 0.2f, R * 0.4f, R * 0.4f);
            g.setColour (Colours::white);
            g.fillEllipse (p.x - R * 0.08f, p.y - R * 0.08f, R * 0.16f, R * 0.16f);

            // znaczek z liczbą modulacji (klik = panel slotów)
            const auto b = Rectangle<float> (ka.getRight() - 15.0f, ka.getY() - 1.0f, 15.0f, 15.0f);
            g.setColour (sc.darker (0.3f));
            g.fillEllipse (b);
            g.setColour (Colours::black);
            g.setFont (uiFont (10.5f, true));
            g.drawText (String (arcs.size()), b, Justification::centred, false);
        }

        drawKnob3D (g, c, R, ang, accent, hover, big);

        // MIDI learn
        if (ctx.proc.midiLearnMode.load())
        {
            const int cc = ctx.proc.getMidiCCFor (param);
            const bool target = ctx.proc.getMidiLearnTarget() == param;
            const float blink = 0.5f + 0.5f * std::sin (ctx.time * 10.0f);
            g.setColour ((target ? Pal::ok.withAlpha (0.25f + 0.35f * blink) : Pal::ok.withAlpha (0.12f)));
            g.fillEllipse (ka.reduced (2.0f));
            if (cc >= 0)
            {
                g.setColour (Colours::black.withAlpha (0.7f));
                const auto b = Rectangle<float> (c.x - 20.0f, c.y - 8.0f, 40.0f, 16.0f);
                g.fillRoundedRectangle (b, 4.0f);
                g.setColour (Pal::ok);
                g.setFont (uiFont (11.0f, true));
                g.drawText ("CC " + String (cc), b, Justification::centred, false);
            }
        }

        // wartość
        if (showValue)
        {
            const float real = spec.range.convertFrom0to1 (norm);
            g.setFont (uiFont (big ? 13.5f : 11.5f, hover));
            g.setColour (hover ? Colours::white : Pal::text.withAlpha (0.85f));
            g.drawText (t.valueText (param, real), getLocalBounds().toFloat().removeFromBottom (14.0f), Justification::centred, false);
        }
    }

    void ModKnob::tick (float dt)
    {
        ignoreUnused (dt);
        if (param < 0) return;
        bool need = ctx.draggingSource || dropHover || ctx.proc.midiLearnMode.load();
        if (! arcs.isEmpty())
        {
            const float mn = ctx.proc.engine.modNorm[(size_t) param].load (std::memory_order_relaxed);
            if (std::abs (mn - shownMod) > 0.0015f) { shownMod = mn; need = true; }
        }
        if (need && isShowing()) repaint();
    }

    void ModKnob::mouseDown (const MouseEvent& e)
    {
        if (e.mods.isPopupMenu()) { showMenu(); return; }
        if (ctx.proc.midiLearnMode.load()) { ctx.proc.setMidiLearnTarget (param); repaint(); return; }
        const auto ka = knobArea();
        if (! arcs.isEmpty() && Rectangle<float> (ka.getRight() - 16.0f, ka.getY() - 2.0f, 17.0f, 17.0f).contains (e.position))
        {
            if (ctx.openSlotPanel) ctx.openSlotPanel (this, "p:" + ctx.proc.table[param].id);
            return;
        }
        Slider::mouseDown (e);
    }

    void ModKnob::showMenu()
    {
        if (param < 0) return;
        PopupMenu m;
        m.addSectionHeader (ctx.proc.table[param].name);
        const int cc = ctx.proc.getMidiCCFor (param);
        m.addItem (1, PL ("MIDI Learn - poruszaj kontrolerem"));
        if (cc >= 0) m.addItem (2, PL ("Usuń MIDI Learn (CC ") + String (cc) + ")");
        m.addSeparator();
        if (ctx.proc.table[param].modulatable)
        {
            m.addItem (3, PL ("Modulacje (") + String (arcs.size()) + ")...", ! arcs.isEmpty());
            m.addItem (4, PL ("Usuń wszystkie modulacje"), ! arcs.isEmpty());
            m.addSeparator();
        }
        m.addItem (5, PL ("Wartość domyślna"));
        SafePointer<ModKnob> safe (this);
        m.showMenuAsync (PopupMenu::Options().withTargetComponent (this), [safe] (int r)
        {
            if (safe == nullptr) return;
            auto& k = *safe;
            if (r == 1) { k.ctx.proc.midiLearnMode = true; k.ctx.proc.setMidiLearnTarget (k.param); }
            if (r == 2) k.ctx.proc.clearMidiLearn (k.param);
            if (r == 3 && k.ctx.openSlotPanel) k.ctx.openSlotPanel (&k, "p:" + k.ctx.proc.table[k.param].id);
            if (r == 4)
            {
                k.ctx.proc.undoManager.beginNewTransaction ("Remove modulation");
                for (auto& a : k.arcs) k.ctx.proc.modTree.removeSlot (a.slot);
                k.ctx.modChanged.sendChangeMessage();
            }
            if (r == 5) k.ctx.proc.setReal (k.param, k.ctx.proc.table[k.param].def);
            k.repaint();
        });
    }

    String ModKnob::getTooltip()
    {
        if (param < 0) return {};
        String s = help.isNotEmpty() ? help : ctx.proc.table[param].name;
        if (ctx.proc.table[param].modulatable) s << PL ("\nPrzeciągnij tu źródło modulacji. Prawy klik: MIDI Learn / modulacje. Shift: precyzyjnie, dwuklik: domyślna.");
        return s;
    }

    bool ModKnob::isInterestedInDragSource (const SourceDetails& d)
    {
        return param >= 0 && ctx.proc.table[param].modulatable && d.description.toString().startsWith ("src:");
    }

    void ModKnob::itemDropped (const SourceDetails& d)
    {
        dropHover = false;
        const auto src = SourceId::fromString (d.description.toString().substring (4));
        ctx.proc.undoManager.beginNewTransaction ("Add modulation");
        const int slot = ctx.proc.modTree.addSlot (src, "p:" + ctx.proc.table[param].id, 0.3f);
        ctx.modChanged.sendChangeMessage();
        if (slot < 0)
            AlertWindow::showMessageBoxAsync (MessageBoxIconType::WarningIcon, "Mateo Saturation Pro", PL ("Wykorzystano wszystkie 50 slotów modulacji."));
        repaint();
    }

    // =========================================================================================
    TreeKnob::TreeKnob (UIContext& c, const String& l, NormalisableRange<double> range, double d, std::function<String (double)> fmt)
        : ctx (c), label (l), format (std::move (fmt)), def (d)
    {
        setSliderStyle (Slider::RotaryVerticalDrag);
        setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
        setRotaryParameters (kA0, kA1, true);
        setNormalisableRange (range);
        setValue (d, dontSendNotification);
        setDoubleClickReturnValue (true, d);
        setMouseDragSensitivity (180);
        setVelocityModeParameters (0.6, 1, 0.0, true, ModifierKeys::shiftModifier);
    }

    TreeKnob::~TreeKnob() { if (node.isValid()) node.removeListener (this); }

    void TreeKnob::bind (ValueTree n, const Identifier& p, const String& modTarget)
    {
        if (node.isValid()) node.removeListener (this);
        node = n; prop = p; target = modTarget;
        if (node.isValid())
        {
            node.addListener (this);
            updating = true;
            setValue ((double) node.getProperty (prop, def), dontSendNotification);
            updating = false;
        }
        repaint();
    }

    void TreeKnob::valueTreePropertyChanged (ValueTree& t, const Identifier& p)
    {
        if (t == node && p == prop && ! updating)
        {
            updating = true;
            setValue ((double) node.getProperty (prop, def), dontSendNotification);
            updating = false;
            repaint();
        }
    }

    void TreeKnob::startedDragging() { ctx.proc.undoManager.beginNewTransaction(); }

    void TreeKnob::valueChanged()
    {
        if (updating || ! node.isValid()) return;
        updating = true;
        node.setProperty (prop, getValue(), &ctx.proc.undoManager);
        updating = false;
    }

    void TreeKnob::mouseDown (const MouseEvent& e)
    {
        if (e.mods.isPopupMenu() && target.isNotEmpty())
        {
            if (ctx.openSlotPanel) ctx.openSlotPanel (this, target);
            return;
        }
        Slider::mouseDown (e);
    }

    void TreeKnob::paint (Graphics& g)
    {
        auto r = getLocalBounds().toFloat();
        const bool hover = isMouseOverOrDragging();
        g.setFont (uiFont (10.5f, true));
        g.setColour (hover ? Pal::text : Pal::textDim);
        g.drawText (label, r.removeFromTop (12.0f), Justification::centred, false);
        auto vr = r.removeFromBottom (12.0f);
        const float s = jmin (r.getWidth(), r.getHeight());
        auto ka = r.withSizeKeepingCentre (s, s);
        const auto c = ka.getCentre();
        const float R = s * 0.5f * 0.68f;
        const float norm = (float) valueToProportionOfLength (getValue());
        const float ang = kA0 + norm * (kA1 - kA0);

        if ((ctx.draggingSource && target.isNotEmpty()) || dropHover)
        {
            g.setColour (Pal::source ((int) ctx.dragSource.type).withAlpha (dropHover ? 0.6f : 0.25f + 0.15f * std::sin (ctx.time * 7.0f)));
            g.drawEllipse (ka.reduced (1.0f), dropHover ? 2.5f : 1.4f);
        }
        Path track, val;
        track.addCentredArc (c.x, c.y, R * 1.25f, R * 1.25f, 0.0f, kA0, kA1, true);
        val.addCentredArc (c.x, c.y, R * 1.25f, R * 1.25f, 0.0f, kA0, ang, true);
        g.setColour (Colours::black.withAlpha (0.6f));
        g.strokePath (track, PathStrokeType (R * 0.18f, PathStrokeType::curved, PathStrokeType::rounded));
        g.setColour (accent);
        g.strokePath (val, PathStrokeType (R * 0.11f, PathStrokeType::curved, PathStrokeType::rounded));
        drawKnob3D (g, c, R, ang, accent, hover);
        g.setFont (uiFont (10.5f));
        g.setColour (Pal::text.withAlpha (0.85f));
        g.drawText (format ? format (getValue()) : String (getValue(), 2), vr, Justification::centred, false);
    }

    bool TreeKnob::isInterestedInDragSource (const SourceDetails& d)
    {
        return target.isNotEmpty() && d.description.toString().startsWith ("src:");
    }

    void TreeKnob::itemDropped (const SourceDetails& d)
    {
        dropHover = false;
        const auto src = SourceId::fromString (d.description.toString().substring (4));
        if (target.contains (":" + src.toString() + ":")) return;   // źródło nie moduluje samego siebie
        ctx.proc.undoManager.beginNewTransaction ("Add modulation");
        ctx.proc.modTree.addSlot (src, target, 0.3f);
        ctx.modChanged.sendChangeMessage();
        repaint();
    }

    // =========================================================================================
    void LedButton::paintButton (Graphics& g, bool over, bool down)
    {
        getLookAndFeel().drawButtonBackground (g, *this, {}, over, down);
        auto r = getLocalBounds().toFloat().reduced (2.0f);
        const bool on = getToggleState();
        auto led = r.removeFromLeft (r.getHeight()).withSizeKeepingCentre (7.0f, 7.0f).translated (3.0f, down ? 1.0f : 0.0f);
        if (on)
        {
            g.setColour (ledColour.withAlpha (0.35f));
            g.fillEllipse (led.expanded (3.0f));
        }
        g.setColour (on ? ledColour.brighter (0.3f) : Colour (0xff2a2226));
        g.fillEllipse (led);
        g.setColour (Colours::black.withAlpha (0.7f));
        g.drawEllipse (led, 0.8f);
        g.setFont (uiFont (jmin (13.0f, (float) getHeight() * 0.5f), true));
        g.setColour (on ? Colours::white : Pal::textDim);
        g.drawFittedText (getButtonText(), r.toNearestInt().translated (0, down ? 1 : 0), Justification::centred, 1, 0.8f);
    }

    // =========================================================================================
    DragValue::DragValue (UIContext& c, int paramIndex, const String& l) : ctx (c), param (paramIndex), label (l)
    {
        setSliderStyle (Slider::LinearBarVertical);
        setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
        setMouseDragSensitivity (220);
        setVelocityModeParameters (0.6, 1, 0.0, true, ModifierKeys::shiftModifier);
        att = std::make_unique<SliderParameterAttachment> (*ctx.proc.param (param), *this, &ctx.proc.undoManager);
        setDoubleClickReturnValue (true, ctx.proc.table[param].def);
        setMouseCursor (MouseCursor::UpDownResizeCursor);
    }

    void DragValue::paint (Graphics& g)
    {
        auto r = getLocalBounds().toFloat();
        drawInsetPanel (g, r.reduced (0.5f), 4.0f);
        const bool hover = isMouseOverOrDragging();
        g.setFont (uiFont (11.0f, true));
        auto lr = r.removeFromLeft (GlyphArrangement::getStringWidth (g.getCurrentFont(), label) + 12.0f);
        g.setColour (Pal::textDim);
        g.drawText (label, lr, Justification::centred, false);
        g.setFont (uiFont (12.5f, true));
        g.setColour (hover ? Colours::white : Pal::accent2);
        g.drawText (ctx.proc.table.valueText (param, (float) getValue()), r.reduced (3.0f, 0.0f), Justification::centred, false);
    }

    // =========================================================================================
    ParamToggle::ParamToggle (UIContext& c, int paramIndex, const String& buttonText, Colour led) : LedButton (buttonText, led), ctx (c)
    {
        setParamIndex (paramIndex);
    }

    void ParamToggle::setParamIndex (int idx)
    {
        att.reset();
        att = std::make_unique<ButtonParameterAttachment> (*ctx.proc.param (idx), *this, &ctx.proc.undoManager);
    }
}
