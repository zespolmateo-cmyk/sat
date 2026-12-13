#include "ModSection.h"
#include "PluginProcessor.h"

namespace msp
{
    using namespace juce;

    String targetDisplayName (UIContext& ctx, const String& tgt)
    {
        if (tgt.startsWith ("p:"))
        {
            const int i = ctx.proc.table.indexOf (tgt.substring (2));
            return i >= 0 ? ctx.proc.table[i].name : tgt;
        }
        if (tgt.startsWith ("s:"))
        {
            auto parts = StringArray::fromTokens (tgt.substring (2), ":", "");
            const auto src = SourceId::fromString (parts[0]);
            const StringArray keys { "freq", "glide", "balance", "phase", "thresh" };
            const StringArray names { "Rate", "Glide", "Balance", "Phase", "Threshold" };
            return src.displayName() + ": " + names[jmax (0, keys.indexOf (parts[1]))];
        }
        if (tgt.startsWith ("slot:")) return "Slot " + String (tgt.substring (5).getIntValue() + 1) + PL (" (ilość)");
        return tgt;
    }

    // =================================================================================================
    SlotPanel::Row::Row (SlotPanel& o, int s) : owner (o), slot (s)
    {
        auto& ctx = owner.ctx;
        auto n = ctx.proc.modTree.slotNode (slot);
        const auto src = SourceId::fromString (n.getProperty (ModIds::src).toString());
        colour = Pal::source ((int) src.type);
        title = owner.source.valid() ? targetDisplayName (ctx, n.getProperty (ModIds::tgt).toString()) : src.displayName();

        amount.setSliderStyle (Slider::LinearHorizontal);
        amount.setTextBoxStyle (Slider::TextBoxRight, false, 48, 18);
        amount.setRange (-100.0, 100.0, 0.1);
        amount.setTextValueSuffix ("%");
        amount.setValue ((double) n.getProperty (ModIds::amt, 0.0f) * 100.0, dontSendNotification);
        amount.setDoubleClickReturnValue (true, 0.0);
        amount.setColour (Slider::thumbColourId, colour);
        amount.onDragStart = [&ctx] { ctx.proc.undoManager.beginNewTransaction ("Mod amount"); };
        amount.onValueChange = [this, &ctx] { ctx.proc.modTree.setSlotAmount (slot, (float) amount.getValue() * 0.01f); ctx.modChanged.sendChangeMessage(); };
        amount.setTooltip (PL ("Głębokość modulacji (-100 ... +100%). Dwuklik: 0. Upuść tu źródło, aby modulować głębokość."));
        enabled.setToggleState ((bool) n.getProperty (ModIds::en, true), dontSendNotification);
        enabled.onClick = [this, &ctx] { ctx.proc.undoManager.beginNewTransaction(); ctx.proc.modTree.setSlotEnabled (slot, enabled.getToggleState()); ctx.modChanged.sendChangeMessage(); };
        enabled.setTooltip (PL ("Włącz / wyłącz slot modulacji"));
        remove.onClick = [this, &ctx] { ctx.proc.undoManager.beginNewTransaction ("Remove slot"); ctx.proc.modTree.removeSlot (slot); ctx.modChanged.sendChangeMessage(); };
        remove.setTooltip (PL ("Usuń slot modulacji"));
        addAndMakeVisible (amount);
        addAndMakeVisible (enabled);
        addAndMakeVisible (remove);
    }

    void SlotPanel::Row::paint (Graphics& g)
    {
        auto r = getLocalBounds().toFloat().reduced (1.0f);
        g.setColour (Colours::black.withAlpha (0.25f));
        g.fillRoundedRectangle (r, 4.0f);
        g.setColour (colour);
        g.fillRoundedRectangle (r.removeFromLeft (4.0f), 2.0f);
        g.setFont (uiFont (12.0f, true));
        g.setColour (Pal::text);
        g.drawFittedText (title, Rectangle<int> (30, 0, 120, getHeight()), Justification::centredLeft, 1, 0.8f);
    }

    void SlotPanel::Row::resized()
    {
        auto r = getLocalBounds().reduced (3);
        r.removeFromLeft (4);
        enabled.setBounds (r.removeFromLeft (22).reduced (0, 2));
        remove.setBounds (r.removeFromRight (24).reduced (0, 2));
        r.removeFromLeft (120);
        amount.setBounds (r);
    }

    void SlotPanel::Row::itemDropped (const SourceDetails& d)
    {
        auto& ctx = owner.ctx;
        const auto src = SourceId::fromString (d.description.toString().substring (4));
        ctx.proc.undoManager.beginNewTransaction ("Mod slot amount");
        ctx.proc.modTree.addSlot (src, "slot:" + String (slot), 0.3f);
        ctx.modChanged.sendChangeMessage();
    }

    SlotPanel::SlotPanel (UIContext& c, const String& t, SourceId s) : ctx (c), target (t), source (s)
    {
        modNode = ctx.proc.modTree.get();
        modNode.addListener (this);
        rebuild();
    }

    SlotPanel::~SlotPanel() { modNode.removeListener (this); }

    void SlotPanel::rebuild()
    {
        rows.clear();
        const auto list = source.valid() ? ctx.proc.modTree.slotsForSource (source) : ctx.proc.modTree.slotsForTarget (target);
        for (int s : list) addAndMakeVisible (rows.add (new Row (*this, s)));
        setSize (420, 36 + jmax (1, rows.size()) * 30 + 8);
        resized();
        repaint();
    }

    void SlotPanel::paint (Graphics& g)
    {
        g.setFont (uiFont (13.0f, true));
        g.setColour (Pal::accent2);
        g.drawText (source.valid() ? source.displayName() + PL (" - cele modulacji") : targetDisplayName (ctx, target) + PL (" - modulacje"),
                    getLocalBounds().removeFromTop (28).reduced (8, 0), Justification::centredLeft, true);
        if (rows.isEmpty())
        {
            g.setColour (Pal::textDim);
            g.setFont (uiFont (12.0f));
            g.drawText (PL ("Brak slotów. Przeciągnij uchwyt źródła na pokrętło."), getLocalBounds().withTrimmedTop (30).reduced (8, 0), Justification::centredLeft, true);
        }
    }

    void SlotPanel::resized()
    {
        auto r = getLocalBounds().reduced (6);
        r.removeFromTop (28);
        for (auto* row : rows) row->setBounds (r.removeFromTop (30));
    }

    // =================================================================================================
    SourceTile::SourceTile (UIContext& c, SourceId s) : ctx (c), id (s)
    {
        addAndMakeVisible (menuButton);
        menuButton.onClick = [this] { showMenu(); };
        menuButton.setTooltip (PL ("Menu źródła: presety, zapis, usunięcie, lista celów"));
        ctx.addAnimated (this);
    }

    SourceTile::~SourceTile() { ctx.removeAnimated (this); }

    ValueTree SourceTile::node() const { return ctx.proc.modTree.sourceNode (id); }

    String SourceTile::typeKey() const
    {
        switch (id.type)
        {
            case SrcType::Lfo:  return "LFO";
            case SrcType::Eg:   return "EG";
            case SrcType::Ef:   return "EF";
            case SrcType::Midi: return "MIDISRC";
            case SrcType::None:
            case SrcType::Xy:
            default:            return "XY";
        }
    }

    float SourceTile::value (SourceId s) const
    {
        const int i = SatEngine::srcValueIndex (s);
        return i >= 0 ? ctx.proc.engine.srcValue[i].load (std::memory_order_relaxed) : 0.0f;
    }

    Rectangle<float> SourceTile::handleArea (int which) const
    {
        if (which == 0) return { 5.0f, 3.0f, 20.0f, 20.0f };
        return { 42.0f, 3.0f, 20.0f, 20.0f };
    }

    void SourceTile::resized()
    {
        menuButton.setBounds (getWidth() - 34, 4, 28, 18);
        body = getLocalBounds().reduced (5).withTrimmedTop (22);
        layoutBody (body);
    }

    void SourceTile::paint (Graphics& g)
    {
        auto r = getLocalBounds().toFloat().reduced (1.0f);
        const auto col = Pal::source ((int) id.type);
        drawInsetPanel (g, r, 6.0f, true);
        g.setColour (col.withAlpha (0.15f));
        g.fillRoundedRectangle (r.withHeight (24.0f), 6.0f);
        g.setColour (col.withAlpha (0.7f));
        g.drawLine (r.getX() + 6.0f, r.getY() + 24.0f, r.getRight() - 6.0f, r.getY() + 24.0f, 1.0f);

        // uchwyt(y) przeciągania
        const bool twoAxis = id.type == SrcType::Xy && ! (bool) node().getProperty (ModIds::slider, false);
        for (int h = 0; h < (twoAxis ? 2 : 1); ++h)
        {
            const auto hr = handleArea (h);
            const float v = std::abs (value (h == 0 ? id : SourceId { SrcType::Xy, id.index + 1 }));
            g.setColour (col.withAlpha (0.25f + 0.35f * v * pulse));
            g.fillEllipse (hr.expanded (2.0f + 3.0f * v));
            ColourGradient hg (col.brighter (0.6f), hr.getX(), hr.getY(), col.darker (0.5f), hr.getRight(), hr.getBottom(), false);
            g.setGradientFill (hg);
            g.fillEllipse (hr);
            g.setColour (hoverHandle == h ? Colours::white : Colours::black.withAlpha (0.7f));
            g.drawEllipse (hr, hoverHandle == h ? 1.6f : 1.0f);
            // strzałki
            const auto c = hr.getCentre();
            g.setColour (Colours::black.withAlpha (0.8f));
            for (int k = 0; k < 4; ++k)
            {
                const float a = (float) k * MathConstants<float>::halfPi;
                const auto d = angleDir (a);
                Path tri;
                tri.addTriangle (c + d * 7.5f, c + d * 4.5f + Point<float> (-d.y, d.x) * 2.6f, c + d * 4.5f - Point<float> (-d.y, d.x) * 2.6f);
                g.fillPath (tri);
            }
            if (twoAxis)
            {
                g.setFont (uiFont (9.0f, true));
                g.setColour (Colours::white);
                g.drawText (h == 0 ? "X" : "Y", hr.translated (21.0f, 0.0f).withWidth (12.0f), Justification::centred, false);
            }
        }

        g.setFont (uiFont (12.5f, true));
        g.setColour (Pal::text);
        g.drawText (id.type == SrcType::Xy ? ("XY " + String (id.index / 2 + 1)) : id.displayName(),
                    Rectangle<float> (twoAxis ? 80.0f : 30.0f, 3.0f, 110.0f, 20.0f), Justification::centredLeft, false);
        const int n = ctx.proc.modTree.slotsForSource (id).size();
        g.setFont (uiFont (11.0f));
        g.setColour (n > 0 ? col : Pal::textFaint);
        g.drawText (String (n) + (n == 1 ? " cel" : " cele"), Rectangle<float> ((float) getWidth() - 96.0f, 3.0f, 54.0f, 20.0f), Justification::centredRight, false);

        paintBody (g, body.toFloat());
    }

    void SourceTile::mouseMove (const MouseEvent& e)
    {
        int h = handleArea (0).expanded (3.0f).contains (e.position) ? 0 : -1;
        const bool twoAxis = id.type == SrcType::Xy && ! (bool) node().getProperty (ModIds::slider, false);
        if (twoAxis && handleArea (1).expanded (3.0f).contains (e.position)) h = 1;
        if (h != hoverHandle) { hoverHandle = h; setMouseCursor (h >= 0 ? MouseCursor::DraggingHandCursor : MouseCursor::NormalCursor); repaint(); }
    }

    void SourceTile::mouseDown (const MouseEvent& e)
    {
        dragStarted = false;
        if (e.mods.isPopupMenu()) showMenu();
        else if (hoverHandle < 0 && e.position.y < 24.0f)
        {
            // klik w liczbę celów
            CallOutBox::launchAsynchronously (std::make_unique<SlotPanel> (ctx, String(), id), getScreenBounds(), nullptr);
        }
    }

    void SourceTile::mouseDrag (const MouseEvent& e)
    {
        if (hoverHandle < 0 || dragStarted || e.getDistanceFromDragStart() < 3) return;
        dragStarted = true;
        startSourceDrag (hoverHandle == 0 ? id : SourceId { SrcType::Xy, id.index + 1 });
    }

    void SourceTile::startSourceDrag (SourceId src)
    {
        auto* dc = DragAndDropContainer::findParentDragContainerFor (this);
        if (dc == nullptr) return;
        const auto col = Pal::source ((int) src.type);
        Image img (Image::ARGB, 34, 34, true);
        {
            Graphics g (img);
            g.setColour (col.withAlpha (0.35f));
            g.fillEllipse (1.0f, 1.0f, 32.0f, 32.0f);
            g.setColour (col);
            g.fillEllipse (7.0f, 7.0f, 20.0f, 20.0f);
            g.setColour (Colours::white);
            g.drawEllipse (7.0f, 7.0f, 20.0f, 20.0f, 1.5f);
        }
        ctx.draggingSource = true;
        ctx.dragSource = src;
        dc->startDragging ("src:" + src.toString(), this, ScaledImage (img), true);
    }

    void SourceTile::showMenu()
    {
        PopupMenu m, pm;
        auto presets = ctx.proc.presets.getSectionPresets (typeKey());
        for (int i = 0; i < presets.size(); ++i) pm.addItem (100 + i, presets[i].name);
        m.addSectionHeader (id.displayName());
        if (id.type != SrcType::Xy)
        {
            m.addSubMenu (PL ("Wczytaj preset"), pm, ! presets.isEmpty());
            m.addItem (2, PL ("Zapisz jako preset..."));
            m.addSeparator();
        }
        m.addItem (3, PL ("Pokaż cele modulacji..."));
        m.addItem (4, PL ("Usuń wszystkie połączenia"));
        m.addSeparator();
        m.addItem (5, PL ("Usuń źródło"));
        SafePointer<SourceTile> safe (this);
        m.showMenuAsync (PopupMenu::Options().withTargetComponent (&menuButton), [safe, presets] (int r)
        {
            if (safe == nullptr || r == 0) return;
            auto& t = *safe;
            auto& um = t.ctx.proc.undoManager;
            if (r >= 100)
            {
                um.beginNewTransaction ("Source preset");
                auto n = t.node();
                const auto& data = presets[r - 100].data;
                for (int i = 0; i < data.getNumProperties(); ++i)
                    if (data.getPropertyName (i) != ModIds::idx)
                        n.setProperty (data.getPropertyName (i), data.getProperty (data.getPropertyName (i)), &um);
            }
            else if (r == 2)
            {
                auto* w = new AlertWindow ("Mateo Saturation Pro", PL ("Nazwa presetu źródła:"), MessageBoxIconType::NoIcon);
                w->addTextEditor ("name", t.id.displayName());
                w->addButton ("Zapisz", 1, KeyPress (KeyPress::returnKey));
                w->addButton ("Anuluj", 0, KeyPress (KeyPress::escapeKey));
                w->enterModalState (true, ModalCallbackFunction::create ([safe, w] (int res)
                {
                    if (safe != nullptr && res == 1)
                        safe->ctx.proc.presets.saveSection (safe->typeKey(), w->getTextEditorContents ("name"), safe->node());
                }), true);
            }
            else if (r == 3) CallOutBox::launchAsynchronously (std::make_unique<SlotPanel> (t.ctx, String(), t.id), t.getScreenBounds(), nullptr);
            else if (r == 4)
            {
                um.beginNewTransaction ("Remove links");
                for (int s : t.ctx.proc.modTree.slotsForSource (t.id)) t.ctx.proc.modTree.removeSlot (s);
                t.ctx.modChanged.sendChangeMessage();
            }
            else if (r == 5)
            {
                um.beginNewTransaction ("Remove source");
                t.ctx.proc.modTree.removeSource (t.id);   // kafelek zostanie usunięty asynchronicznie
            }
        });
    }

    void SourceTile::tick (float dt)
    {
        pulse = 0.5f + 0.5f * std::sin (ctx.time * 4.0f);
        ignoreUnused (dt);
        if (isShowing()) repaint();
    }

    String SourceTile::getTooltip()
    {
        return PL ("Przeciągnij okrągły uchwyt na dowolne pokrętło (lub parametr innego źródła), aby utworzyć modulację. Prawy klik: menu.");
    }

    // =================================================================================================
    namespace
    {
        String fmtHz (double v)  { return v >= 10.0 ? String (v, 1) + " Hz" : String (v, 2) + " Hz"; }
        String fmtSec (double v) { return v >= 1.0 ? String (v, 2) + " s" : String (roundToInt (v * 1000.0)) + " ms"; }
        String fmtPct (double v) { return String (roundToInt (v * 100.0)) + "%"; }
        NormalisableRange<double> logRange (double lo, double hi) { NormalisableRange<double> r (lo, hi); r.setSkewForCentre (std::sqrt (lo * hi)); return r; }

        // ---- edytor kroków LFO --------------------------------------------------------------------
        class StepEditor : public Component, public SettableTooltipClient
        {
        public:
            StepEditor (UIContext& c, SourceId s) : ctx (c), id (s) {}

            LfoCfg cfg() const { return readLfo (ctx.proc.modTree.sourceNode (id)); }

            void paint (Graphics& g) override
            {
                auto r = getLocalBounds().toFloat();
                drawInsetPanel (g, r, 4.0f);
                r = r.reduced (3.0f);
                const auto c = cfg();
                const auto col = Pal::source (1);
                const int n = c.numSteps;
                const float w = r.getWidth() / (float) n, mid = r.getCentreY();
                g.setColour (Colours::white.withAlpha (0.08f));
                g.drawHorizontalLine ((int) mid, r.getX(), r.getRight());
                for (int i = 0; i < n; ++i)
                {
                    const float x = r.getX() + (float) i * w;
                    const float v = c.value[i];
                    const float y = mid - v * r.getHeight() * 0.5f;
                    g.setColour (col.withAlpha (i == hoverStep ? 0.45f : 0.25f));
                    g.fillRect (Rectangle<float> (x + 1.0f, jmin (y, mid), w - 2.0f, std::abs (y - mid)));
                    if (c.random[i])
                    {
                        g.setColour (Pal::accent2);
                        g.setFont (uiFont (9.0f, true));
                        g.drawText ("?", Rectangle<float> (x, r.getY(), w, 10.0f), Justification::centred, false);
                    }
                    if (i > 0)
                    {
                        g.setColour (Colours::white.withAlpha (0.05f));
                        g.drawVerticalLine ((int) x, r.getY(), r.getBottom());
                    }
                }
                // kształt fali
                Path wave;
                for (int k = 0; k <= 160; ++k)
                {
                    const float ph = (float) k / 160.0f;
                    const float v = ModEngine::lfoValueAt (c, jmin (ph, 0.99999f), nullptr);
                    const float x = r.getX() + ph * r.getWidth(), y = mid - v * r.getHeight() * 0.5f;
                    if (k == 0) wave.startNewSubPath (x, y); else wave.lineTo (x, y);
                }
                g.setColour (col);
                g.strokePath (wave, PathStrokeType (1.6f));
                // głowica odtwarzania
                const float ph = ctx.proc.engine.lfoPhase[jlimit (0, kMaxLfo - 1, id.index)].load();
                const float px = r.getX() + ph * r.getWidth();
                g.setColour (Colours::white.withAlpha (0.7f));
                g.drawVerticalLine ((int) px, r.getY(), r.getBottom());
                const float vy = mid - ctx.proc.engine.srcValue[SatEngine::srcValueIndex (id)].load() * r.getHeight() * 0.5f;
                g.setColour (col.withAlpha (0.4f));
                g.fillEllipse (px - 5.0f, vy - 5.0f, 10.0f, 10.0f);
                g.setColour (Colours::white);
                g.fillEllipse (px - 2.5f, vy - 2.5f, 5.0f, 5.0f);
            }

            int stepAt (float x) const
            {
                const auto r = getLocalBounds().toFloat().reduced (3.0f);
                return jlimit (0, cfg().numSteps - 1, (int) ((x - r.getX()) / r.getWidth() * (float) cfg().numSteps));
            }

            void setStep (const MouseEvent& e)
            {
                const auto r = getLocalBounds().toFloat().reduced (3.0f);
                auto c = cfg();
                const int s = stepAt (e.position.x);
                float v = jlimit (-1.0f, 1.0f, (r.getCentreY() - e.position.y) / (r.getHeight() * 0.5f));
                if (e.mods.isShiftDown()) v = std::round (v * 4.0f) / 4.0f;
                c.value[s] = v;
                auto n = ctx.proc.modTree.sourceNode (id);
                n.setProperty (ModIds::steps, encodeSteps (c), &ctx.proc.undoManager);
            }

            void mouseMove (const MouseEvent& e) override { hoverStep = stepAt (e.position.x); }
            void mouseExit (const MouseEvent&) override   { hoverStep = -1; }
            void mouseDown (const MouseEvent& e) override
            {
                if (e.mods.isPopupMenu()) { stepMenu (stepAt (e.position.x)); return; }
                ctx.proc.undoManager.beginNewTransaction ("LFO step");
                setStep (e);
            }
            void mouseDrag (const MouseEvent& e) override { if (! e.mods.isPopupMenu()) setStep (e); }
            void mouseDoubleClick (const MouseEvent& e) override
            {
                auto c = cfg(); const int s = stepAt (e.position.x);
                c.value[s] = 0.0f;
                ctx.proc.modTree.sourceNode (id).setProperty (ModIds::steps, encodeSteps (c), &ctx.proc.undoManager);
            }

            void stepMenu (int s)
            {
                auto c = cfg();
                PopupMenu m;
                m.addSectionHeader ("Krok " + String (s + 1));
                const StringArray curves { "Liniowa", "Kwadrat", "Pierwiastek", "Sinus" };
                for (int i = 0; i < 4; ++i) m.addItem (1 + i, PL ("Krzywa: ") + curves[i], true, c.curve[s] == i);
                m.addSeparator();
                for (int i = 0; i <= 4; ++i) m.addItem (10 + i, "Glide " + String (i * 25) + "%", true, std::abs (c.glide[s] - (float) i * 0.25f) < 0.01f);
                m.addSeparator();
                m.addItem (20, PL ("Losowa wartość"), true, c.random[s]);
                m.addItem (21, PL ("Ten sam kształt dla wszystkich kroków"));
                SafePointer<StepEditor> safe (this);
                m.showMenuAsync (PopupMenu::Options(), [safe, s] (int r)
                {
                    if (safe == nullptr || r == 0) return;
                    auto cf = safe->cfg();
                    if (r >= 1 && r <= 4) cf.curve[s] = r - 1;
                    if (r >= 10 && r <= 14) cf.glide[s] = (float) (r - 10) * 0.25f;
                    if (r == 20) cf.random[s] = ! cf.random[s];
                    if (r == 21) for (int k = 0; k < kMaxSteps; ++k) { cf.curve[k] = cf.curve[s]; cf.glide[k] = cf.glide[s]; }
                    safe->ctx.proc.undoManager.beginNewTransaction ("LFO step");
                    safe->ctx.proc.modTree.sourceNode (safe->id).setProperty (ModIds::steps, encodeSteps (cf), &safe->ctx.proc.undoManager);
                });
            }

            UIContext& ctx;
            SourceId id;
            int hoverStep = -1;
        };

        // ---- Step LFO --------------------------------------------------------------------------------
        class LfoTile : public SourceTile, private ValueTree::Listener
        {
        public:
            LfoTile (UIContext& c, SourceId s)
                : SourceTile (c, s), steps (c, s),
                  rate (c, "RATE", logRange (0.01, 50.0), 1.0, fmtHz),
                  syncRate (c, "RATE", NormalisableRange<double> (0.0, 10.0, 1.0), 4.0, [] (double v) { return syncNames()[roundToInt (v)]; }),
                  glide (c, "GLIDE", NormalisableRange<double> (0.0, 1.0), 0.0, fmtPct)
            {
                auto n = node();
                rate.bind (n, ModIds::freq, "s:" + s.toString() + ":freq");
                syncRate.bind (n, ModIds::syncIdx);
                glide.bind (n, ModIds::glide, "s:" + s.toString() + ":glide");
                for (auto* k : { &rate, &syncRate, &glide }) k->setAccent (Pal::source (1));
                rate.setHelp (PL ("Częstotliwość LFO (Hz). Można ją modulować innym źródłem."));
                syncRate.setHelp (PL ("Długość cyklu zsynchronizowana z tempem (takty)."));
                glide.setHelp (PL ("Globalne wygładzanie przejść między krokami."));
                sync.setTooltip (PL ("Synchronizacja z tempem projektu"));
                minus.setTooltip (PL ("Mniej kroków"));
                plus.setTooltip (PL ("Więcej kroków (maks. 16)"));
                steps.setTooltip (PL ("Rysuj wartości kroków myszą (Shift: przyciąganie). Prawy klik: krzywa / glide / losowość. Dwuklik: zero."));
                sync.setToggleState ((bool) n.getProperty (ModIds::sync, false), dontSendNotification);
                sync.onClick = [this] { ctx.proc.undoManager.beginNewTransaction(); node().setProperty (ModIds::sync, sync.getToggleState(), &ctx.proc.undoManager); updateSync(); };
                minus.onClick = [this] { changeSteps (-1); };
                plus.onClick = [this] { changeSteps (1); };
                for (auto* comp : std::initializer_list<Component*> { &steps, &rate, &syncRate, &glide, &sync, &minus, &plus }) addAndMakeVisible (comp);
                n.addListener (this);
                watched = n;
                updateSync();
            }
            ~LfoTile() override { watched.removeListener (this); }

            void valueTreePropertyChanged (ValueTree&, const Identifier& p) override
            {
                if (p == ModIds::sync) { sync.setToggleState ((bool) node().getProperty (ModIds::sync, false), dontSendNotification); updateSync(); }
            }
            void updateSync() { rate.setVisible (! sync.getToggleState()); syncRate.setVisible (sync.getToggleState()); }
            void changeSteps (int d)
            {
                auto n = node();
                ctx.proc.undoManager.beginNewTransaction();
                n.setProperty (ModIds::numSteps, jlimit (1, kMaxSteps, (int) n.getProperty (ModIds::numSteps, 2) + d), &ctx.proc.undoManager);
            }
            void layoutBody (Rectangle<int> r) override
            {
                steps.setBounds (r.removeFromLeft (136));
                r.removeFromLeft (4);
                auto bottom = r.removeFromBottom (20);
                sync.setBounds (bottom.removeFromLeft (46));
                plus.setBounds (bottom.removeFromRight (18));
                countArea = bottom.removeFromRight (18);
                minus.setBounds (bottom.removeFromRight (18));
                auto k = r.removeFromLeft (r.getWidth() / 2);
                rate.setBounds (k); syncRate.setBounds (k);
                glide.setBounds (r);
            }
            void paintBody (Graphics& g, Rectangle<float> r) override
            {
                g.setFont (uiFont (10.0f));
                g.setColour (Pal::textDim);
                ignoreUnused (r);
                g.drawText (String ((int) node().getProperty (ModIds::numSteps, 2)), countArea.toFloat(), Justification::centred, false);
            }

            StepEditor steps;
            TreeKnob rate, syncRate, glide;
            LedButton sync { "SYNC", Pal::source (1) };
            TextButton minus { "-" }, plus { "+" };
            ValueTree watched;
            Rectangle<int> countArea;
        };

        // ---- Envelope Generator ---------------------------------------------------------------------
        class EgTile : public SourceTile
        {
        public:
            EgTile (UIContext& c, SourceId s)
                : SourceTile (c, s),
                  thr (c, "THR", NormalisableRange<double> (-80.0, 0.0), -30.0, [] (double v) { return String (roundToInt (v)) + " dB"; }),
                  att (c, "ATT", logRange (0.0005, 5.0), 0.005, fmtSec),
                  dec (c, "DEC", logRange (0.001, 5.0), 0.2, fmtSec),
                  sus (c, "SUS", NormalisableRange<double> (0.0, 1.0), 0.5, fmtPct),
                  rel (c, "REL", logRange (0.001, 10.0), 0.3, fmtSec)
            {
                auto n = node();
                thr.bind (n, ModIds::thr, "s:" + s.toString() + ":thresh");
                att.bind (n, ModIds::attack); dec.bind (n, ModIds::decay); sus.bind (n, ModIds::sustain); rel.bind (n, ModIds::release);
                for (auto* k : { &thr, &att, &dec, &sus, &rel }) { k->setAccent (Pal::source (2)); addAndMakeVisible (k); }
                thr.setHelp (PL ("Próg wyzwalania obwiedni (dB). Detekcja transjentów sygnału wyzwalającego."));
                att.setHelp ("Attack"); dec.setHelp ("Decay"); sus.setHelp ("Sustain"); rel.setHelp ("Release");
                trigger.addItemList (triggerNames(), 1);
                trigger.setSelectedItemIndex ((int) n.getProperty (ModIds::trig, 0), dontSendNotification);
                trigger.onChange = [this] { ctx.proc.undoManager.beginNewTransaction(); node().setProperty (ModIds::trig, trigger.getSelectedItemIndex(), &ctx.proc.undoManager); };
                trigger.setTooltip (PL ("Sygnał wyzwalający: wejście, sidechain, wybrane pasmo lub nuty MIDI"));
                addAndMakeVisible (trigger);
            }
            void layoutBody (Rectangle<int> r) override
            {
                auto top = r.removeFromTop (38);
                trigger.setBounds (top.removeFromRight (92).withSizeKeepingCentre (92, 20));
                curve = top.reduced (0, 1);
                const int w = r.getWidth() / 5;
                for (auto* k : { &thr, &att, &dec, &sus, &rel }) k->setBounds (r.removeFromLeft (w));
            }
            void paintBody (Graphics& g, Rectangle<float>) override
            {
                auto r = curve.toFloat().withTrimmedRight (4.0f);
                drawInsetPanel (g, r, 4.0f);
                r = r.reduced (3.0f);
                const auto c = readEg (node());
                const float total = c.attack + c.decay + 0.3f + c.release;
                auto X = [&] (float t) { return r.getX() + r.getWidth() * t / total; };
                Path p;
                p.startNewSubPath (r.getX(), r.getBottom());
                p.lineTo (X (c.attack), r.getY());
                p.lineTo (X (c.attack + c.decay), r.getBottom() - c.sustain * r.getHeight());
                p.lineTo (X (c.attack + c.decay + 0.3f), r.getBottom() - c.sustain * r.getHeight());
                p.lineTo (r.getRight(), r.getBottom());
                const auto col = Pal::source (2);
                g.setColour (col.withAlpha (0.15f));
                Path f (p); f.closeSubPath(); g.fillPath (f);
                g.setColour (col);
                g.strokePath (p, PathStrokeType (1.5f));
                const float v = value (id);
                g.setColour (col.withAlpha (0.8f));
                g.fillRect (Rectangle<float> (r.getRight() - 4.0f, r.getBottom() - v * r.getHeight(), 4.0f, v * r.getHeight()));
            }
            TreeKnob thr, att, dec, sus, rel;
            ComboBox trigger;
            Rectangle<int> curve;
        };

        // ---- Envelope Follower -------------------------------------------------------------------------
        class EfTile : public SourceTile
        {
        public:
            EfTile (UIContext& c, SourceId s)
                : SourceTile (c, s),
                  att (c, "ATTACK", logRange (0.0005, 1.0), 0.01, fmtSec),
                  rel (c, "RELEASE", logRange (0.005, 5.0), 0.15, fmtSec)
            {
                auto n = node();
                att.bind (n, ModIds::attack); rel.bind (n, ModIds::release);
                for (auto* k : { &att, &rel }) { k->setAccent (Pal::source (3)); addAndMakeVisible (k); }
                trigger.addItemList (triggerNames(), 1);
                for (int i = 8; i < triggerNames().size(); ++i) trigger.setItemEnabled (i + 1, false);
                trigger.setSelectedItemIndex ((int) n.getProperty (ModIds::trig, 0), dontSendNotification);
                trigger.onChange = [this] { ctx.proc.undoManager.beginNewTransaction(); node().setProperty (ModIds::trig, trigger.getSelectedItemIndex(), &ctx.proc.undoManager); };
                trigger.setTooltip (PL ("Sygnał śledzony przez obwiednię: wejście, sidechain lub pasmo"));
                transient.setToggleState ((bool) n.getProperty (ModIds::transient, false), dontSendNotification);
                transient.onClick = [this] { ctx.proc.undoManager.beginNewTransaction(); node().setProperty (ModIds::transient, transient.getToggleState(), &ctx.proc.undoManager); };
                transient.setTooltip (PL ("Wykrywanie transjentów - reaguje tylko na uderzenia, nie na ciągły poziom"));
                addAndMakeVisible (trigger); addAndMakeVisible (transient);
            }
            void layoutBody (Rectangle<int> r) override
            {
                hist = r.removeFromLeft (104).reduced (0, 2);
                r.removeFromLeft (4);
                auto top = r.removeFromTop (22);
                trigger.setBounds (top);
                auto bottom = r.removeFromBottom (20);
                transient.setBounds (bottom);
                att.setBounds (r.removeFromLeft (r.getWidth() / 2));
                rel.setBounds (r);
            }
            void tick (float dt) override
            {
                history[(size_t) histPos] = value (id);
                histPos = (histPos + 1) % (int) history.size();
                SourceTile::tick (dt);
            }
            void paintBody (Graphics& g, Rectangle<float>) override
            {
                auto r = hist.toFloat();
                drawInsetPanel (g, r, 4.0f);
                r = r.reduced (3.0f);
                const auto col = Pal::source (3);
                Path p;
                const int n = (int) history.size();
                for (int i = 0; i < n; ++i)
                {
                    const float v = jlimit (0.0f, 1.0f, history[(size_t) ((histPos + i) % n)]);
                    const float x = r.getX() + r.getWidth() * (float) i / (float) (n - 1), y = r.getBottom() - v * r.getHeight();
                    if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
                }
                Path f (p); f.lineTo (r.getRight(), r.getBottom()); f.lineTo (r.getX(), r.getBottom()); f.closeSubPath();
                g.setColour (col.withAlpha (0.18f)); g.fillPath (f);
                g.setColour (col); g.strokePath (p, PathStrokeType (1.4f));
            }
            TreeKnob att, rel;
            ComboBox trigger;
            LedButton transient { "TRANSJENT", Pal::source (3) };
            Rectangle<int> hist;
            std::vector<float> history = std::vector<float> (90, 0.0f);
            int histPos = 0;
        };

        // ---- MIDI Source ---------------------------------------------------------------------------------
        class MidiTile : public SourceTile
        {
        public:
            MidiTile (UIContext& c, SourceId s)
                : SourceTile (c, s), ccKnob (c, "CC", NormalisableRange<double> (0.0, 127.0, 1.0), 1.0, [] (double v) { return String (roundToInt (v)); })
            {
                auto n = node();
                input.addItemList (midiInputNames(), 1);
                input.setSelectedItemIndex ((int) n.getProperty (ModIds::input, 0), dontSendNotification);
                input.onChange = [this] { ctx.proc.undoManager.beginNewTransaction(); node().setProperty (ModIds::input, input.getSelectedItemIndex(), &ctx.proc.undoManager); ccKnob.setVisible (input.getSelectedItemIndex() == miController); };
                curve.addItemList (midiCurveNames(), 1);
                curve.setSelectedItemIndex ((int) n.getProperty (ModIds::curve, 0), dontSendNotification);
                curve.onChange = [this] { ctx.proc.undoManager.beginNewTransaction(); node().setProperty (ModIds::curve, curve.getSelectedItemIndex(), &ctx.proc.undoManager); };
                ccKnob.bind (n, ModIds::cc);
                ccKnob.setAccent (Pal::source (4));
                ccKnob.setVisible (input.getSelectedItemIndex() == miController);
                input.setTooltip (PL ("Źródło MIDI: velocity, pitch bend, mod wheel, aftertouch, numer nuty lub dowolny kontroler CC"));
                curve.setTooltip (PL ("Krzywa odpowiedzi"));
                addAndMakeVisible (input); addAndMakeVisible (curve); addAndMakeVisible (ccKnob);
            }
            void layoutBody (Rectangle<int> r) override
            {
                bar = r.removeFromBottom (14);
                r.removeFromBottom (4);
                auto left = r.removeFromLeft (150);
                input.setBounds (left.removeFromTop (24));
                left.removeFromTop (6);
                curve.setBounds (left.removeFromTop (24));
                ccKnob.setBounds (r.reduced (4, 0));
            }
            void paintBody (Graphics& g, Rectangle<float>) override
            {
                auto r = bar.toFloat();
                drawInsetPanel (g, r, 3.0f);
                const float v = jlimit (-1.0f, 1.0f, value (id));
                g.setColour (Pal::source (4));
                g.fillRoundedRectangle (r.reduced (2.0f).withWidth ((r.getWidth() - 4.0f) * std::abs (v)), 2.0f);
            }
            ComboBox input, curve;
            TreeKnob ccKnob;
            Rectangle<int> bar;
        };

        // ---- XY Controller / Slider ----------------------------------------------------------------------
        class XyTile : public SourceTile
        {
        public:
            XyTile (UIContext& c, SourceId s) : SourceTile (c, s)
            {
                auto n = node();
                bipolar.setToggleState ((bool) n.getProperty (ModIds::bipolar, true), dontSendNotification);
                bipolar.onClick = [this] { ctx.proc.undoManager.beginNewTransaction(); node().setProperty (ModIds::bipolar, bipolar.getToggleState(), &ctx.proc.undoManager); };
                bipolar.setTooltip (PL ("Bipolarny: środek = brak modulacji. Unipolarny: od zera w górę."));
                addAndMakeVisible (bipolar);
                setRepaintsOnMouseActivity (true);
            }
            bool isSlider() const { return (bool) node().getProperty (ModIds::slider, false); }
            int pad() const { return id.index / 2; }
            void layoutBody (Rectangle<int> r) override
            {
                bipolar.setBounds (r.removeFromRight (78).removeFromBottom (22));
                padArea = isSlider() ? r.withSizeKeepingCentre (r.getWidth() - 6, 26) : r.withWidth (jmin (r.getWidth(), 150)).reduced (2);
            }
            void paintBody (Graphics& g, Rectangle<float>) override
            {
                auto r = padArea.toFloat();
                drawInsetPanel (g, r, 5.0f);
                const auto col = Pal::source (5);
                const float x = ctx.proc.getReal (ctx.proc.table.idx.xy[pad()][0]);
                const float y = ctx.proc.getReal (ctx.proc.table.idx.xy[pad()][1]);
                g.setColour (Colours::white.withAlpha (0.06f));
                g.drawVerticalLine ((int) r.getCentreX(), r.getY(), r.getBottom());
                if (! isSlider()) g.drawHorizontalLine ((int) r.getCentreY(), r.getX(), r.getRight());
                const float px = r.getX() + 8.0f + x * (r.getWidth() - 16.0f);
                const float py = isSlider() ? r.getCentreY() : r.getBottom() - 8.0f - y * (r.getHeight() - 16.0f);
                if (! isSlider())
                {
                    g.setColour (col.withAlpha (0.2f));
                    g.drawLine (px, r.getY(), px, r.getBottom(), 1.0f);
                    g.drawLine (r.getX(), py, r.getRight(), py, 1.0f);
                }
                g.setColour (col.withAlpha (0.3f + 0.2f * pulse));
                g.fillEllipse (px - 11.0f, py - 11.0f, 22.0f, 22.0f);
                ColourGradient hg (Colours::white, px - 3.0f, py - 4.0f, col.darker (0.4f), px + 4.0f, py + 6.0f, true);
                g.setGradientFill (hg);
                g.fillEllipse (px - 7.0f, py - 7.0f, 14.0f, 14.0f);
            }
            void setFromMouse (const MouseEvent& e)
            {
                auto r = padArea.toFloat();
                const float x = jlimit (0.0f, 1.0f, (e.position.x - r.getX() - 8.0f) / (r.getWidth() - 16.0f));
                const float y = jlimit (0.0f, 1.0f, (r.getBottom() - 8.0f - e.position.y) / (r.getHeight() - 16.0f));
                for (int a = 0; a < (isSlider() ? 1 : 2); ++a)
                {
                    auto* p = ctx.proc.param (ctx.proc.table.idx.xy[pad()][a]);
                    p->setValueNotifyingHost (a == 0 ? x : y);
                }
            }
            void mouseDown (const MouseEvent& e) override
            {
                if (padArea.contains (e.getPosition()) && ! e.mods.isPopupMenu())
                {
                    padDrag = true;
                    for (int a = 0; a < 2; ++a) ctx.proc.param (ctx.proc.table.idx.xy[pad()][a])->beginChangeGesture();
                    setFromMouse (e);
                    return;
                }
                SourceTile::mouseDown (e);
            }
            void mouseDrag (const MouseEvent& e) override { if (padDrag) setFromMouse (e); else SourceTile::mouseDrag (e); }
            void mouseUp (const MouseEvent&) override
            {
                if (padDrag) for (int a = 0; a < 2; ++a) ctx.proc.param (ctx.proc.table.idx.xy[pad()][a])->endChangeGesture();
                padDrag = false;
            }
            String getTooltip() override { return PL ("Pad XY: przeciągaj punkt, aby sterować wieloma parametrami naraz (automatyzowalny). Uchwyty X / Y przeciągnij na pokrętła."); }

            LedButton bipolar { "BIPOLAR", Pal::source (5) };
            Rectangle<int> padArea;
            bool padDrag = false;
        };
    }

    // =================================================================================================
    ModSection::ModSection (UIContext& c) : ctx (c)
    {
        addButton.setButtonText (PL ("+ ŹRÓDŁO"));
        addButton.setTooltip (PL ("Dodaj źródło modulacji: Step LFO (XLFO), Envelope Generator, Envelope Follower, MIDI, XY"));
        addButton.onClick = [this] { showAddMenu(); };
        addAndMakeVisible (addButton);
        viewport.setViewedComponent (&strip, false);
        viewport.setScrollBarsShown (false, true);
        viewport.setScrollBarThickness (8);
        addAndMakeVisible (viewport);
        ctx.proc.apvts.state.addListener (this);
        rebuild();
    }

    ModSection::~ModSection() { ctx.proc.apvts.state.removeListener (this); }

    void ModSection::handleAsyncUpdate()
    {
        rebuild();
        ctx.modChanged.sendChangeMessage();
        slotsChanged = false;
    }

    void ModSection::rebuild()
    {
        const auto sources = ctx.proc.modTree.listSources();
        String sig;
        for (auto& s : sources) sig << s.toString() << (s.type == SrcType::Xy ? String ((int) (bool) ctx.proc.modTree.sourceNode (s).getProperty (ModIds::slider, false)) : String()) << ";";
        if (sig == lastSignature) { repaint(); return; }
        lastSignature = sig;

        tiles.clear();
        for (auto& s : sources)
        {
            SourceTile* t = nullptr;
            switch (s.type)
            {
                case SrcType::Lfo:  t = new LfoTile (ctx, s); break;
                case SrcType::Eg:   t = new EgTile (ctx, s); break;
                case SrcType::Ef:   t = new EfTile (ctx, s); break;
                case SrcType::Midi: t = new MidiTile (ctx, s); break;
                case SrcType::Xy:   t = new XyTile (ctx, s); break;
                case SrcType::None:
                default: break;
            }
            if (t != nullptr) strip.addAndMakeVisible (tiles.add (t));
        }
        resized();
        repaint();
    }

    void ModSection::showAddMenu()
    {
        PopupMenu m;
        m.addSectionHeader (PL ("Dodaj źródło modulacji"));
        m.addItem (1, PL ("Step LFO (XLFO, 16 kroków)"));
        m.addItem (2, "Envelope Generator (EG)");
        m.addItem (3, "Envelope Follower (EF)");
        m.addItem (4, "MIDI Source");
        m.addItem (5, "XY Controller");
        m.addItem (6, "XY Slider");
        SafePointer<ModSection> safe (this);
        m.showMenuAsync (PopupMenu::Options().withTargetComponent (&addButton), [safe] (int r)
        {
            if (safe == nullptr || r == 0) return;
            const SrcType types[] = { SrcType::None, SrcType::Lfo, SrcType::Eg, SrcType::Ef, SrcType::Midi, SrcType::Xy, SrcType::Xy };
            safe->ctx.proc.undoManager.beginNewTransaction ("Add source");
            const auto id = safe->ctx.proc.modTree.addSource (types[r], r == 6);
            if (! id.valid())
                AlertWindow::showMessageBoxAsync (MessageBoxIconType::InfoIcon, "Mateo Saturation Pro", PL ("Osiągnięto maksymalną liczbę źródeł tego typu."));
            safe->rebuild();
            safe->viewport.setViewPosition (jmax (0, safe->strip.getWidth() - safe->viewport.getWidth()), 0);
        });
    }

    void ModSection::paint (Graphics& g)
    {
        auto r = getLocalBounds().toFloat();
        drawInsetPanel (g, r, 8.0f);
        auto left = r.reduced (8.0f).removeFromLeft (112.0f);
        g.setFont (uiFont (14.0f, true).withExtraKerningFactor (0.12f));
        g.setColour (Pal::text);
        g.drawText ("MODULACJA", left.removeFromTop (22.0f), Justification::centredLeft, false);
        const int used = ctx.proc.modTree.numSlotsUsed();
        g.setFont (uiFont (11.5f));
        g.setColour (Pal::textDim);
        g.drawText ("Sloty: " + String (used) + " / " + String (kMaxSlots), left.removeFromBottom (16.0f), Justification::centredLeft, false);
        g.setFont (uiFont (10.5f));
        g.setColour (Pal::textFaint);
        g.drawFittedText (PL ("Przeciągnij uchwyt źródła na pokrętło"), left.withTrimmedTop (34.0f).withTrimmedBottom (4.0f).toNearestInt(), Justification::topLeft, 4, 0.9f);

        if (tiles.isEmpty())
        {
            g.setFont (uiFont (13.0f));
            g.setColour (Pal::textFaint);
            g.drawText (PL ("Brak źródeł - kliknij \"+ ŹRÓDŁO\", aby dodać LFO, obwiednię, follower, MIDI lub pad XY."),
                        viewport.getBounds().toFloat(), Justification::centred, true);
        }
    }

    void ModSection::resized()
    {
        auto r = getLocalBounds().reduced (8);
        auto left = r.removeFromLeft (112);
        addButton.setBounds (left.getX(), left.getY() + 26, 104, 26);
        r.removeFromLeft (6);
        viewport.setBounds (r);
        const int h = r.getHeight() - 10;
        strip.setSize (jmax (r.getWidth(), tiles.size() * (SourceTile::width + 6)), r.getHeight());
        int x = 0;
        for (auto* t : tiles) { t->setBounds (x, 0, SourceTile::width, h); x += SourceTile::width + 6; }
    }
}
