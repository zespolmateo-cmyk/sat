#include "BandPanel.h"
#include "BandDisplay.h"
#include "PluginProcessor.h"

namespace msp
{
    using namespace juce;

    static String styleBlurb (const String& category)
    {
        if (category == "Tube")        return PL ("Lampa: miękkie, parzyste harmoniczne, dynamiczny \"sag\".");
        if (category == "Tape")        return PL ("Taśma: kompresja szczytów, nasycenie góry, ciepły dół.");
        if (category == "Saturation")  return PL ("Saturacja: czyste, symetryczne zaokrąglenie szczytów.");
        if (category == "Transformer") return PL ("Transformator: nasycenie basu, gęstość i masa.");
        if (category == "Amp")         return PL ("Wzmacniacz: dwa stopnie przesteru + kolumna głośnikowa.");
        return PL ("Efekty: kreatywne zniekształcenia (rozmazanie, oktawa, fałdowanie, bitcrush).");
    }

    BandPanel::BandPanel (UIContext& c)
        : ctx (c),
          power (c, c.proc.table.idx.band[0][bpOn], "ON", Pal::ok),
          mix (c, -1, "MIX", Pal::accent2),
          feedback (c, -1, "FEEDBACK", Pal::accent2),
          fbFreq (c, -1, "FREQ", Pal::accent2),
          dynamics (c, -1, "DYNAMIKA", Pal::accent2),
          drive (c, -1, "DRIVE", Pal::accent, true),
          drivePan (c, -1, "D.PAN", Pal::accent2),
          bass (c, -1, "BASS", Pal::cream),
          mid (c, -1, "MID", Pal::cream),
          treble (c, -1, "TREBLE", Pal::cream),
          pres (c, -1, "PRES", Pal::cream),
          level (c, -1, "LEVEL", Pal::accent2),
          levelPan (c, -1, "PAN", Pal::accent2)
    {
        addAndMakeVisible (content);
        for (auto* comp : std::initializer_list<Component*> { &power, &styleButton, &prevStyle, &nextStyle, &presetButton, &removeButton,
                                                             &mix, &feedback, &fbFreq, &dynamics, &drive, &drivePan,
                                                             &bass, &mid, &treble, &pres, &level, &levelPan })
            content.addAndMakeVisible (comp);

        styleButton.onClick  = [this] { showStyleMenu(); };
        prevStyle.onClick    = [this] { stepStyle (-1); };
        nextStyle.onClick    = [this] { stepStyle (1); };
        presetButton.onClick = [this] { showPresetMenu(); };
        removeButton.onClick = [this]
        {
            const int nb = roundToInt (ctx.proc.getReal (ctx.proc.table.idx.bands));
            if (nb <= 1) return;
            BandOps::removeBand (ctx, band);
            if (ctx.selectBand) ctx.selectBand (jmax (0, band - 1));
        };

        styleButton.setTooltip (PL ("Typ zniekształcenia pasma - 28 stylów w 6 kategoriach. Każdy zachowuje kremowy, producencki charakter (CREAM)."));
        prevStyle.setTooltip (PL ("Poprzedni styl"));
        nextStyle.setTooltip (PL ("Następny styl"));
        presetButton.setTooltip (PL ("Presety pasma: wczytaj gotowe ustawienia lub zapisz własne."));
        removeButton.setTooltip (PL ("Usuń to pasmo (połącz z sąsiednim)."));
        power.setHelp (PL ("Włącz / wyłącz pasmo. Wyłączone pasmo przechodzi bez przetwarzania."));

        mix.setHelp (PL ("MIX: proporcja sygnału przetworzonego do czystego w tym paśmie (równoległa saturacja)."));
        feedback.setHelp (PL ("FEEDBACK: sprzężenie zwrotne wokół zniekształcenia - rezonans i \"śpiew\" przy częstotliwości FREQ."));
        fbFreq.setHelp (PL ("FREQ: częstotliwość rezonansu sprzężenia zwrotnego."));
        dynamics.setHelp (PL ("DYNAMIKA: w prawo - kompresja / pompowanie (punch), w lewo - ekspansja / bramka."));
        drive.setHelp (PL ("DRIVE: ilość zniekształcenia. Głośność jest automatycznie wyrównywana, więc słyszysz barwę, nie głośność."));
        drivePan.setHelp (PL ("PAN DRIVE: więcej zniekształcenia w lewym lub prawym kanale (albo Mid/Side w trybie M/S)."));
        bass.setHelp (PL ("BASS: półka niskich tonów po zniekształceniu (100 Hz)."));
        mid.setHelp (PL ("MID: korekcja środka (900 Hz)."));
        treble.setHelp (PL ("TREBLE: półka wysokich tonów (4.5 kHz)."));
        pres.setHelp (PL ("PRESENCE: obecność / powietrze (9 kHz)."));
        level.setHelp (PL ("LEVEL: poziom wyjściowy pasma (-inf ... +36 dB)."));
        levelPan.setHelp (PL ("PAN: panorama wyjścia pasma."));

        ctx.addAnimated (this);
        ctx.selectionChanged.addChangeListener (this);
        attachBand (0);
    }

    BandPanel::~BandPanel()
    {
        ctx.selectionChanged.removeChangeListener (this);
        ctx.removeAnimated (this);
    }

    void BandPanel::changeListenerCallback (ChangeBroadcaster*)
    {
        if (ctx.selectedBand != band)
        {
            slide = ctx.selectedBand > band ? 1.0f : -1.0f;
            attachBand (ctx.selectedBand);
        }
        repaint();
    }

    void BandPanel::attachBand (int b)
    {
        band = jlimit (0, kMaxBands - 1, b);
        const auto* bi = ctx.proc.table.idx.band[band];
        power.setParamIndex (bi[bpOn]);
        mix.setParamIndex (bi[bpMix]);
        feedback.setParamIndex (bi[bpFb]);
        fbFreq.setParamIndex (bi[bpFbFreq]);
        dynamics.setParamIndex (bi[bpDyn]);
        drive.setParamIndex (bi[bpDrive]);
        drivePan.setParamIndex (bi[bpDrivePan]);
        bass.setParamIndex (bi[bpBass]);
        mid.setParamIndex (bi[bpMid]);
        treble.setParamIndex (bi[bpTreble]);
        pres.setParamIndex (bi[bpPres]);
        level.setParamIndex (bi[bpLevel]);
        levelPan.setParamIndex (bi[bpLevelPan]);
        const auto col = Pal::band (band);
        drive.setAccent (col);
        repaint();
    }

    void BandPanel::stepStyle (int delta)
    {
        const int pi = ctx.proc.table.idx.band[band][bpStyle];
        const int cur = roundToInt (ctx.proc.getReal (pi));
        ctx.proc.setReal (pi, (float) ((cur + delta + kNumStyles) % kNumStyles));
    }

    void BandPanel::showStyleMenu()
    {
        const int pi = ctx.proc.table.idx.band[band][bpStyle];
        const int cur = roundToInt (ctx.proc.getReal (pi));
        PopupMenu m;
        for (auto& cat : styleCategories())
        {
            m.addSectionHeader (cat);
            for (int s = 0; s < kNumStyles; ++s)
                if (cat == styleDef (s).category)
                    m.addItem (s + 1, styleDef (s).name, true, s == cur);
        }
        SafePointer<BandPanel> safe (this);
        m.showMenuAsync (PopupMenu::Options().withTargetComponent (&styleButton).withMinimumNumColumns (2).withMaximumNumColumns (3),
                         [safe, pi] (int r) { if (safe != nullptr && r > 0) safe->ctx.proc.setReal (pi, (float) (r - 1)); });
    }

    void BandPanel::showPresetMenu()
    {
        auto list = ctx.proc.presets.getSectionPresets ("BAND");
        PopupMenu m;
        m.addSectionHeader (PL ("Presety pasma"));
        for (int i = 0; i < list.size(); ++i) m.addItem (i + 1, list[i].name);
        m.addSeparator();
        m.addItem (1000, PL ("Zapisz pasmo jako preset..."));
        SafePointer<BandPanel> safe (this);
        m.showMenuAsync (PopupMenu::Options().withTargetComponent (&presetButton), [safe, list] (int r)
        {
            if (safe == nullptr || r == 0) return;
            if (r == 1000)
            {
                auto* w = new AlertWindow ("Mateo Saturation Pro", PL ("Nazwa presetu pasma:"), MessageBoxIconType::NoIcon);
                w->addTextEditor ("name", "Moje pasmo");
                w->addButton ("Zapisz", 1, KeyPress (KeyPress::returnKey));
                w->addButton ("Anuluj", 0, KeyPress (KeyPress::escapeKey));
                w->enterModalState (true, ModalCallbackFunction::create ([safe, w] (int res)
                {
                    if (safe != nullptr && res == 1)
                        safe->ctx.proc.presets.saveSection ("BAND", w->getTextEditorContents ("name"), safe->ctx.proc.presets.captureBand (safe->band));
                }), true);
                return;
            }
            safe->ctx.proc.presets.applyBand (safe->band, list[r - 1].data);
        });
    }

    void BandPanel::tick (float dt)
    {
        bool need = false;
        if (std::abs (slide) > 0.001f)
        {
            slide *= std::pow (0.0005f, dt * 2.0f);
            if (std::abs (slide) < 0.002f) slide = 0.0f;
            content.setTransform (AffineTransform::translation (slide * 40.0f, 0.0f));
            content.setAlpha (1.0f - std::abs (slide) * 0.7f);
            need = true;
        }
        const float act = jlimit (0.0f, 1.0f, ctx.proc.engine.bandActivity[band].load() * 3.0f) * ctx.proc.getReal (ctx.proc.table.idx.band[band][bpDrive]) * 0.01f;
        if (std::abs (act - glow) > 0.01f) { glow += (act - glow) * jmin (1.0f, dt * 8.0f); need = true; }
        // nazwa stylu na przycisku
        const int style = roundToInt (ctx.proc.getReal (ctx.proc.table.idx.band[band][bpStyle]));
        if (styleButton.getButtonText() != styleDef (style).name) { styleButton.setButtonText (styleDef (style).name); need = true; }
        const int nb = roundToInt (ctx.proc.getReal (ctx.proc.table.idx.bands));
        removeButton.setEnabled (nb > 1);
        if (need && isShowing()) repaint();
    }

    void BandPanel::paint (Graphics& g)
    {
        auto r = getLocalBounds().toFloat();
        drawInsetPanel (g, r, 8.0f, true);
        const auto col = Pal::band (band);

        // pasek koloru pasma i nagłówek
        auto head = r.reduced (8.0f).removeFromLeft (220.0f).translated (slide * 40.0f, 0.0f);
        g.setColour (col);
        g.fillRoundedRectangle (head.removeFromLeft (5.0f), 2.5f);
        head.removeFromLeft (8.0f);
        g.setFont (uiFont (18.0f, true).withExtraKerningFactor (0.08f));
        g.setColour (Colours::white);
        g.drawText ("PASMO " + String (band + 1), head.removeFromTop (24.0f).withTrimmedLeft (52.0f), Justification::centredLeft, false);

        const int nb = roundToInt (ctx.proc.getReal (ctx.proc.table.idx.bands));
        const float lo = band == 0 ? 20.0f : ctx.proc.getReal (ctx.proc.table.idx.xFreq[band - 1]);
        const float hi = band >= nb - 1 ? 20000.0f : ctx.proc.getReal (ctx.proc.table.idx.xFreq[band]);
        g.setFont (uiFont (12.5f));
        g.setColour (col.brighter (0.3f));
        g.drawText (formatHz (lo) + "  -  " + formatHz (hi), head.removeFromTop (16.0f).withTrimmedLeft (52.0f), Justification::centredLeft, false);

        const int style = roundToInt (ctx.proc.getReal (ctx.proc.table.idx.band[band][bpStyle]));
        g.setFont (uiFont (11.5f));
        g.setColour (Pal::textDim);
        g.drawFittedText (styleBlurb (styleDef (style).category), Rectangle<int> ((int) head.getX(), (int) head.getBottom() - 34, (int) head.getWidth(), 30),
                          Justification::centredLeft, 2, 0.9f);

        // podświetlenie za DRIVE (żar)
        const auto dk = drive.getBounds().toFloat().translated (content.getX() + slide * 40.0f, content.getY());
        const auto dc = dk.getCentre().translated (0.0f, 2.0f);
        const float rr = dk.getHeight() * 0.48f;
        ColourGradient hg (col.withAlpha (0.12f + 0.45f * glow), dc.x, dc.y, col.withAlpha (0.0f), dc.x + rr, dc.y, true);
        g.setGradientFill (hg);
        g.fillEllipse (dc.x - rr, dc.y - rr, rr * 2.0f, rr * 2.0f);

        // separatory sekcji
        g.setColour (Colours::white.withAlpha (0.06f));
        for (auto* comp : { &mix, &dynamics, &bass, &level })
        {
            const float x = (float) comp->getX() + content.getX() - 8.0f;
            g.drawVerticalLine ((int) x, r.getY() + 14.0f, r.getBottom() - 14.0f);
        }
        g.setFont (uiFont (10.5f, true).withExtraKerningFactor (0.15f));
        g.setColour (Pal::textFaint);
        g.drawText ("TONE", Rectangle<float> ((float) bass.getX() + content.getX(), r.getY() + 4.0f, (float) (pres.getRight() - bass.getX()), 12.0f), Justification::centred, false);
    }

    void BandPanel::paintOverChildren (Graphics& g)
    {
        if (ctx.proc.getBaseNorm (ctx.proc.table.idx.band[band][bpOn]) < 0.5f)
        {
            g.setColour (Colours::black.withAlpha (0.35f));
            g.fillRoundedRectangle (getLocalBounds().toFloat().withTrimmedLeft (236.0f).reduced (4.0f), 6.0f);
        }
    }

    void BandPanel::resized()
    {
        content.setBounds (getLocalBounds());
        auto r = getLocalBounds().reduced (8);
        auto head = r.removeFromLeft (220).withTrimmedLeft (13);
        power.setBounds (head.getX(), head.getY() + 2, 46, 20);
        auto row = Rectangle<int> (head.getX(), head.getY() + 44, head.getWidth(), 26);
        prevStyle.setBounds (row.removeFromLeft (24));
        nextStyle.setBounds (row.removeFromRight (24));
        styleButton.setBounds (row.reduced (3, 0));
        auto row2 = Rectangle<int> (head.getX(), head.getY() + 76, head.getWidth(), 22);
        removeButton.setBounds (row2.removeFromRight (28));
        presetButton.setBounds (row2.removeFromLeft (110));

        r.removeFromLeft (14);
        const int h = r.getHeight();
        auto place = [&] (Component& comp, int w, int hh = -1) { comp.setBounds (r.removeFromLeft (w).withSizeKeepingCentre (w, hh < 0 ? h : hh)); };
        place (mix, 70, h - 30);
        place (feedback, 70, h - 30);
        place (fbFreq, 58, h - 50);
        r.removeFromLeft (12);
        place (dynamics, 72, h - 30);
        place (drive, 128);
        place (drivePan, 58, h - 50);
        r.removeFromLeft (14);
        place (bass, 56, h - 56);
        place (mid, 56, h - 56);
        place (treble, 56, h - 56);
        place (pres, 60, h - 56);
        r.removeFromLeft (14);
        place (level, 74, h - 30);
        place (levelPan, 56, h - 50);
    }
}
