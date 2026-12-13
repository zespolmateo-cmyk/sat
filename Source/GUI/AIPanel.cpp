#include "AIPanel.h"
#include "PluginProcessor.h"

namespace msp
{
    using namespace juce;

    AIPanel::AIPanel (UIContext& c) : ctx (c)
    {
        const auto tn = SatAI::targetNames();
        for (int i = 0; i < tn.size(); ++i)
        {
            auto* b = targetButtons.add (new TextButton (tn[i]));
            b->setClickingTogglesState (true);
            b->setRadioGroupId (101);
            b->setToggleState (i == target, dontSendNotification);
            b->onClick = [this, i] { target = i; };
            addAndMakeVisible (b);
        }
        const auto cn = SatAI::characterNames();
        for (int i = 0; i < cn.size(); ++i)
        {
            auto* b = charButtons.add (new TextButton (cn[i]));
            b->setClickingTogglesState (true);
            b->setRadioGroupId (102);
            b->setToggleState (i == character, dontSendNotification);
            b->onClick = [this, i] { character = i; };
            b->setColour (TextButton::buttonOnColourId, Pal::accent2.darker (0.4f));
            addAndMakeVisible (b);
        }
        listen.setButtonText (PL ("SŁUCHAJ I DOPASUJ"));
        listen.setColour (TextButton::buttonColourId, Pal::accent.darker (0.3f));
        listen.onClick = [this] { start(); };
        listen.setTooltip (PL ("Odtwórz materiał w DAW - AI posłucha ok. 6 s, przeanalizuje widmo i dynamikę, a potem dobierze pasma, style i drive symulując silnik na Twoim nagraniu."));
        applyUndo.onClick = [this]
        {
            if (ctx.proc.canUndoAI()) { ctx.proc.undoAI(); applyUndo.setButtonText (PL ("Cofnięto")); applyUndo.setEnabled (false); }
        };
        close.onClick = [this] { if (stage == Stage::Listening) ctx.proc.analyzer.cancel(); setVisible (false); if (onClose) onClose(); };
        explanation.setMultiLine (true);
        explanation.setReadOnly (true);
        explanation.setScrollbarsShown (true);
        explanation.setFont (uiFont (13.0f));
        explanation.setColour (TextEditor::backgroundColourId, Colour (0xcc0c0a0b));
        for (auto* comp : std::initializer_list<Component*> { &listen, &applyUndo, &close, &explanation }) addAndMakeVisible (comp);

        Random rng (77);
        for (int i = 0; i < 26; ++i) nodes.push_back ({ { rng.nextFloat(), rng.nextFloat() }, rng.nextFloat() * 6.28f });
        ctx.addAnimated (this);
        setStage (Stage::Choose);
    }

    AIPanel::~AIPanel() { ctx.removeAnimated (this); }

    void AIPanel::open()
    {
        appear = 0.0f;
        if (stage != Stage::Listening && stage != Stage::Thinking) setStage (Stage::Choose);
        setVisible (true);
        toFront (true);
    }

    void AIPanel::setStage (Stage s)
    {
        stage = s;
        stageTime = 0.0f;
        const bool choose = s == Stage::Choose || s == Stage::NoSignal;
        for (auto* b : targetButtons) b->setVisible (choose);
        for (auto* b : charButtons) b->setVisible (choose);
        listen.setVisible (choose);
        explanation.setVisible (s == Stage::Done);
        applyUndo.setVisible (s == Stage::Done);
        if (s == Stage::Done) { applyUndo.setButtonText (PL ("Cofnij zmiany AI")); applyUndo.setEnabled (true); }
        resized();
        repaint();
    }

    void AIPanel::start()
    {
        ctx.proc.analyzer.start();
        setStage (Stage::Listening);
    }

    void AIPanel::tick (float dt)
    {
        if (! isVisible()) return;
        stageTime += dt;
        appear = jmin (1.0f, appear + dt * 4.0f);
        auto& an = ctx.proc.analyzer;
        if (stage == Stage::Listening)
        {
            if (an.hasResult())
            {
                ctx.proc.launchAI (an.takeResult(), target, character);
                setStage (Stage::Thinking);
            }
            else if (stageTime > 20.0f && an.getProgress() < 0.05f)
            {
                an.cancel();
                setStage (Stage::NoSignal);
            }
        }
        else if (stage == Stage::Thinking)
        {
            SatAI::Suggestion s;
            if (ctx.proc.takeAISuggestion (s))
            {
                ctx.proc.applyAISuggestion (s);
                resultName = s.name;
                explanation.setText (s.explanation, false);
                setStage (Stage::Done);
            }
        }
        repaint();
    }

    void AIPanel::mouseDown (const MouseEvent&) {}

    void AIPanel::paint (Graphics& g)
    {
        // przyciemnienie tła
        g.setColour (Colours::black.withAlpha (0.55f * appear));
        g.fillAll();

        auto card = getLocalBounds().toFloat().withSizeKeepingCentre (640.0f, 470.0f).translated (0.0f, (1.0f - appear) * 30.0f);
        drawGlow (g, card, Pal::accent.withAlpha (0.4f), 14.0f);
        ColourGradient bg (Pal::panel2, card.getX(), card.getY(), Pal::bg, card.getX(), card.getBottom(), false);
        g.setGradientFill (bg);
        g.fillRoundedRectangle (card, 12.0f);
        g.setColour (Pal::accent.withAlpha (0.7f));
        g.drawRoundedRectangle (card.reduced (0.5f), 12.0f, 1.5f);

        // sieć neuronowa w tle - pulsuje podczas słuchania / myślenia
        const bool active = stage == Stage::Listening || stage == Stage::Thinking;
        const float t = ctx.time;
        auto net = card.reduced (20.0f);
        for (size_t i = 0; i < nodes.size(); ++i)
            for (size_t j = i + 1; j < nodes.size(); ++j)
            {
                const auto a = net.getRelativePoint (nodes[i].p.x, nodes[i].p.y), b = net.getRelativePoint (nodes[j].p.x, nodes[j].p.y);
                const float d = a.getDistanceFrom (b);
                if (d > 150.0f) continue;
                const float s = active ? 0.5f + 0.5f * std::sin (t * 5.0f + nodes[i].phase + nodes[j].phase) : 0.3f;
                g.setColour (Pal::accent.withAlpha ((1.0f - d / 150.0f) * 0.12f * s));
                g.drawLine ({ a, b }, 1.0f);
            }
        for (auto& n : nodes)
        {
            const auto p = net.getRelativePoint (n.p.x, n.p.y);
            const float s = active ? 0.5f + 0.5f * std::sin (t * 6.0f + n.phase) : 0.4f;
            g.setColour (Pal::accent2.withAlpha (0.12f + 0.3f * s));
            g.fillEllipse (p.x - 2.5f, p.y - 2.5f, 5.0f, 5.0f);
        }

        // tytuł z animowanym gradientem
        auto title = card.reduced (24.0f, 16.0f).removeFromTop (34.0f);
        const float sweep = std::fmod (t * 0.4f, 1.0f);
        ColourGradient tg (Pal::accent, title.getX() + title.getWidth() * (sweep - 0.5f), 0.0f, Pal::accent2, title.getX() + title.getWidth() * (sweep + 0.5f), 0.0f, false);
        tg.addColour (0.5, Colours::white);
        g.setGradientFill (tg);
        g.setFont (uiFont (24.0f, true).withExtraKerningFactor (0.1f));
        g.drawText ("AI SATURATION ASSIST", title, Justification::centredLeft, false);
        g.setColour (Pal::textDim);
        g.setFont (uiFont (12.0f));
        g.drawText (PL ("lokalna sztuczna inteligencja - analiza Twojego materiału"), title.translated (0.0f, 26.0f), Justification::centredLeft, false);

        auto body = card.reduced (24.0f).withTrimmedTop (64.0f);
        g.setFont (uiFont (12.5f, true).withExtraKerningFactor (0.1f));
        if (stage == Stage::Choose || stage == Stage::NoSignal)
        {
            g.setColour (Pal::accent2);
            g.drawText (PL ("1. CO PRZETWARZASZ?"), body.removeFromTop (18.0f), Justification::centredLeft, false);
            body.removeFromTop (84.0f);
            g.drawText (PL ("2. JAKI CHARAKTER?"), body.removeFromTop (18.0f), Justification::centredLeft, false);
            if (stage == Stage::NoSignal)
            {
                g.setColour (Pal::red);
                g.setFont (uiFont (13.0f, true));
                g.drawText (PL ("Brak sygnału - włącz odtwarzanie w DAW i spróbuj ponownie."), card.reduced (24.0f).removeFromBottom (86.0f).removeFromTop (20.0f), Justification::centred, false);
            }
        }
        else if (active)
        {
            const auto c = card.getCentre().translated (0.0f, 10.0f);
            const float prog = stage == Stage::Listening ? ctx.proc.analyzer.getProgress() : ctx.proc.getAIProgress();
            const float R = 70.0f;
            g.setColour (Colours::black.withAlpha (0.5f));
            g.drawEllipse (c.x - R, c.y - R, 2 * R, 2 * R, 8.0f);
            Path arc;
            arc.addCentredArc (c.x, c.y, R, R, 0.0f, 0.0f, MathConstants<float>::twoPi * jmax (0.02f, prog), true);
            g.setColour (stage == Stage::Listening ? Pal::source (1) : Pal::accent);
            g.strokePath (arc, PathStrokeType (8.0f, PathStrokeType::curved, PathStrokeType::rounded));
            // wirujące segmenty
            for (int k = 0; k < 3; ++k)
            {
                Path sp;
                const float a = t * (2.0f + (float) k) + (float) k * 2.1f;
                sp.addCentredArc (c.x, c.y, R - 16.0f - (float) k * 9.0f, R - 16.0f - (float) k * 9.0f, 0.0f, a, a + 1.2f, true);
                g.setColour (Pal::accent2.withAlpha (0.5f - (float) k * 0.12f));
                g.strokePath (sp, PathStrokeType (3.0f, PathStrokeType::curved, PathStrokeType::rounded));
            }
            g.setColour (Colours::white);
            g.setFont (uiFont (26.0f, true));
            g.drawText (String (roundToInt (prog * 100.0f)) + "%", Rectangle<float> (c.x - 60, c.y - 16, 120, 32), Justification::centred, false);
            g.setFont (uiFont (15.0f, true));
            g.setColour (Pal::text);
            g.drawText (stage == Stage::Listening ? PL ("AI słucha... odtwarzaj materiał") : PL ("AI dopasowuje brzmienie (symulacja silnika)..."),
                        Rectangle<float> (card.getX(), c.y + R + 16.0f, card.getWidth(), 22.0f), Justification::centred, false);
        }
        else if (stage == Stage::Done)
        {
            g.setColour (Pal::ok);
            g.drawText (PL ("GOTOWE: ") + resultName.toUpperCase(), body.removeFromTop (18.0f), Justification::centredLeft, false);
        }
    }

    void AIPanel::resized()
    {
        auto card = getLocalBounds().withSizeKeepingCentre (640, 470).reduced (24);
        card.removeFromTop (64);
        auto body = card;
        body.removeFromTop (22);
        auto row1 = body.removeFromTop (34), row2 = body.removeFromTop (34);
        const int w = card.getWidth() / 4;
        for (int i = 0; i < targetButtons.size(); ++i)
            targetButtons[i]->setBounds ((i < 4 ? row1 : row2).withX (card.getX() + (i % 4) * w).withWidth (w).reduced (3));
        body.removeFromTop (22 + 16);
        auto row3 = body.removeFromTop (36);
        const int w2 = card.getWidth() / charButtons.size();
        for (int i = 0; i < charButtons.size(); ++i)
            charButtons[i]->setBounds (row3.withX (card.getX() + i * w2).withWidth (w2).reduced (3));

        auto bottom = card.removeFromBottom (40);
        close.setBounds (bottom.removeFromRight (110).reduced (3));
        listen.setBounds (bottom.removeFromLeft (240).reduced (3));
        applyUndo.setBounds (listen.getBounds());
        explanation.setBounds (card.withTrimmedTop (24).withTrimmedBottom (8));
    }
}
