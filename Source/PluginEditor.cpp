#include "PluginEditor.h"

using namespace msp;
using namespace juce;

namespace
{
    constexpr int kWood = 22;
    // układ (współrzędne bazowe 1200 x 800)
    const Rectangle<int> rHeader  { kWood + 8, kWood + 6, 1200 - 2 * kWood - 16, 56 };
    const Rectangle<int> rDisplay { kWood + 8, kWood + 68, 1200 - 2 * kWood - 16, 318 };
    const Rectangle<int> rPanel   { kWood + 8, kWood + 392, 1200 - 2 * kWood - 16, 166 };
    const Rectangle<int> rMod     { kWood + 8, kWood + 564, 1200 - 2 * kWood - 16, 140 };
    const Rectangle<int> rBottom  { kWood + 8, kWood + 710, 1200 - 2 * kWood - 16, 26 };
    const Rectangle<int> rHelp    { kWood + 8, kWood + 738, 1200 - 2 * kWood - 16, 18 };
    const float kScales[] = { 0.8f, 1.0f, 1.2f, 1.45f };
}

MateoSaturationProAudioProcessorEditor::MateoSaturationProAudioProcessorEditor (MateoSaturationProAudioProcessor& p)
    : AudioProcessorEditor (&p), proc (p), ctx (p),
      display (ctx), bandPanel (ctx), modSection (ctx), aiPanel (ctx),
      cream (ctx, p.table.idx.cream, "CREAM", Pal::cream),
      linear (ctx, p.table.idx.linear, "LINEAR PHASE"),
      ms (ctx, p.table.idx.ms, "M/S"),
      unrestricted (ctx, p.table.idx.unrestricted, "FB UNRESTR."),
      bypass (ctx, p.table.idx.bypass, "BYPASS", Pal::red),
      inGain (ctx, p.table.idx.inGain, "IN"),
      outGain (ctx, p.table.idx.outGain, "OUT"),
      mixValue (ctx, p.table.idx.mix, "MIX"),
      inPan (ctx, p.table.idx.inPan, "IN PAN"),
      outPan (ctx, p.table.idx.outPan, "OUT PAN")
{
    setLookAndFeel (&lnf);
    LookAndFeel::setDefaultLookAndFeel (&lnf);
    addAndMakeVisible (root);
    root.setBounds (0, 0, baseW, baseH);

    root.addAndMakeVisible (display);
    root.addAndMakeVisible (bandPanel);
    root.addAndMakeVisible (modSection);
    display.setBounds (rDisplay);
    bandPanel.setBounds (rPanel);
    modSection.setBounds (rMod);

    for (auto* b : { &presetName, &presetPrev, &presetNext, &undoButton, &redoButton, &abA, &abB, &abCopy, &aiButton, &helpButton, &sizeButton })
        root.addAndMakeVisible (b);
    root.addAndMakeVisible (cream);
    for (auto* c : std::initializer_list<Component*> { &midiLearn, &linear, &ms, &unrestricted, &bypass, &hq, &inGain, &outGain, &mixValue, &inPan, &outPan })
        root.addAndMakeVisible (c);

    // ---- nagłówek ----
    presetName.onClick = [this] { showPresetMenu(); };
    presetPrev.onClick = [this] { stepPreset (-1); };
    presetNext.onClick = [this] { stepPreset (1); };
    undoButton.onClick = [this] { proc.undoManager.undo(); };
    redoButton.onClick = [this] { proc.undoManager.redo(); };
    abA.setClickingTogglesState (true); abB.setClickingTogglesState (true);
    abA.setRadioGroupId (7); abB.setRadioGroupId (7);
    abA.setToggleState (true, dontSendNotification);
    abA.onClick = [this] { if (abA.getToggleState()) proc.selectAB (0); };
    abB.onClick = [this] { if (abB.getToggleState()) proc.selectAB (1); };
    abCopy.onClick = [this] { proc.copyAB(); };
    aiButton.onClick = [this] { aiPanel.open(); };
    helpButton.setClickingTogglesState (true);
    helpButton.onClick = [this]
    {
        if (helpButton.getToggleState()) tooltips = std::make_unique<TooltipWindow> (this, 500);
        else tooltips.reset();
    };
    sizeButton.onClick = [this] { showSizeMenu(); };

    presetName.setTooltip (PL ("Przeglądarka presetów: fabryczne (kategorie), użytkownika, zapis."));
    presetPrev.setTooltip (PL ("Poprzedni preset")); presetNext.setTooltip (PL ("Następny preset"));
    undoButton.setTooltip (PL ("Cofnij (Ctrl+Z)")); redoButton.setTooltip (PL ("Ponów (Ctrl+Shift+Z)"));
    abA.setTooltip (PL ("Porównanie A/B - ustawienie A")); abB.setTooltip (PL ("Porównanie A/B - ustawienie B"));
    abCopy.setTooltip (PL ("Kopiuj bieżące ustawienie do drugiego slotu A/B"));
    aiButton.setTooltip (PL ("AI SATURATION ASSIST - sztuczna inteligencja słucha materiału i dobiera ustawienia."));
    helpButton.setTooltip (PL ("Pomoc: włącz dymki z opisami. Pasek na dole zawsze pokazuje podpowiedź dla elementu pod myszą."));
    sizeButton.setTooltip (PL ("Rozmiar okna, pełny ekran, akceleracja GPU"));
    cream.setHelp (PL ("CREAM: kremowy, producencki charakter - wygładza ostre harmoniczne (2.5-5 kHz), dodaje ciepła i miękko ogranicza szczyty. Działa zawsze, niezależnie od stylu."));
    aiButton.setColour (TextButton::buttonColourId, Pal::accent.darker (0.2f));

    // ---- dolny pasek ----
    midiLearn.onClick = [this] { proc.midiLearnMode = midiLearn.getToggleState(); if (! midiLearn.getToggleState()) proc.setMidiLearnTarget (-1); };
    midiLearn.setTooltip (PL ("MIDI Learn: kliknij pokrętło, potem porusz kontrolerem MIDI. Prawy klik na pokrętle: usuń przypisanie."));
    linear.setHelp (PL ("Linear Phase: zwrotnice i nadpróbkowanie o liniowej fazie (brak przesunięć fazowych, większa latencja)."));
    ms.setHelp (PL ("Mid/Side: przetwarzanie środka (L) i boków (R) zamiast lewego i prawego kanału."));
    unrestricted.setHelp (PL ("Unrestricted feedback: sprzężenie zwrotne nie jest wygaszane w ciszy (może samo oscylować)."));
    bypass.setHelp (PL ("Bypass z płynnym przejściem i kompensacją opóźnienia."));
    hq.addItemList (hqNames(), 1);
    hqAtt = std::make_unique<ComboBoxParameterAttachment> (*proc.param (proc.table.idx.hq), hq, &proc.undoManager);
    hq.setTooltip (PL ("Jakość (nadpróbkowanie): Normal = 2x, Good = 8x, Superb = 32x (najlepsza, duże obciążenie CPU - zalecane przy eksporcie)."));
    inGain.setHelp (PL ("Wzmocnienie wejściowe (przeciągnij w pionie, dwuklik = 0 dB)"));
    outGain.setHelp (PL ("Wzmocnienie wyjściowe"));
    mixValue.setHelp (PL ("Globalny mix: równoległa saturacja całego sygnału (wyrównany fazowo)"));
    inPan.setHelp (PL ("Panorama wejścia")); outPan.setHelp (PL ("Panorama wyjścia"));

    // ---- kontekst ----
    ctx.selectBand = [this] (int b)
    {
        const int nb = roundToInt (proc.getReal (proc.table.idx.bands));
        ctx.selectedBand = jlimit (0, jmax (0, nb - 1), b);
        ctx.selectionChanged.sendChangeMessage();
    };
    ctx.openSlotPanel = [this] (Component* c, const String& target)
    {
        CallOutBox::launchAsynchronously (std::make_unique<SlotPanel> (ctx, target, SourceId {}), getLocalArea (c, c->getLocalBounds()), this);
    };

    addChildComponent (aiPanel);
    aiPanel.onClose = [this] { aiPanel.setVisible (false); };

    // rozmiar
    constrainer.setFixedAspectRatio ((double) baseW / baseH);
    constrainer.setSizeLimits (baseW * 6 / 10, baseH * 6 / 10, baseW * 2, baseH * 2);
    setConstrainer (&constrainer);
    setResizable (true, true);
    setScale (kScales[jlimit (0, 3, proc.uiSize.load())]);

    if (proc.getGpuEnabled()) gl.attachTo (*this);
    setWantsKeyboardFocus (true);
    lastTime = Time::getMillisecondCounterHiRes();
    startTimerHz (60);
}

MateoSaturationProAudioProcessorEditor::~MateoSaturationProAudioProcessorEditor()
{
    stopTimer();
    gl.detach();
    if (&LookAndFeel::getDefaultLookAndFeel() == &lnf)
        LookAndFeel::setDefaultLookAndFeel (nullptr);
    setLookAndFeel (nullptr);
}

void MateoSaturationProAudioProcessorEditor::setScale (float s)
{
    scale = jlimit (0.6f, 2.0f, s);
    setSize (roundToInt (baseW * scale), roundToInt (baseH * scale));
}

void MateoSaturationProAudioProcessorEditor::resized()
{
    scale = (float) getWidth() / (float) baseW;
    root.setTransform (AffineTransform::scale (scale));
    aiPanel.setBounds (getLocalBounds());

    // nagłówek
    auto h = rHeader;
    h.removeFromLeft (280);
    auto right = h.removeFromRight (510);
    auto presetArea = h.withSizeKeepingCentre (jmin (h.getWidth(), 330), 30);
    presetPrev.setBounds (presetArea.removeFromLeft (28));
    presetNext.setBounds (presetArea.removeFromRight (28));
    presetName.setBounds (presetArea.reduced (3, 0));
    auto rr = right.withSizeKeepingCentre (right.getWidth(), 30);
    sizeButton.setBounds (rr.removeFromRight (52));
    rr.removeFromRight (4);
    helpButton.setBounds (rr.removeFromRight (30));
    rr.removeFromRight (8);
    aiButton.setBounds (rr.removeFromRight (64));
    rr.removeFromRight (8);
    cream.setBounds (Rectangle<int> (rr.removeFromRight (62).getX(), rHeader.getY() - 2, 62, rHeader.getHeight() + 4));
    rr.removeFromRight (8);
    abCopy.setBounds (rr.removeFromRight (52));
    abB.setBounds (rr.removeFromRight (30));
    abA.setBounds (rr.removeFromRight (30));
    rr.removeFromRight (8);
    redoButton.setBounds (rr.removeFromRight (54));
    undoButton.setBounds (rr.removeFromRight (54));

    // dolny pasek
    auto b = rBottom;
    midiLearn.setBounds (b.removeFromLeft (104)); b.removeFromLeft (4);
    linear.setBounds (b.removeFromLeft (118)); b.removeFromLeft (4);
    hq.setBounds (b.removeFromLeft (120)); b.removeFromLeft (4);
    ms.setBounds (b.removeFromLeft (56)); b.removeFromLeft (4);
    unrestricted.setBounds (b.removeFromLeft (104));
    bypass.setBounds (b.removeFromRight (84)); b.removeFromRight (6);
    outPan.setBounds (b.removeFromRight (98)); b.removeFromRight (3);
    outGain.setBounds (b.removeFromRight (84)); b.removeFromRight (3);
    mixValue.setBounds (b.removeFromRight (80)); b.removeFromRight (3);
    inPan.setBounds (b.removeFromRight (92)); b.removeFromRight (3);
    inGain.setBounds (b.removeFromRight (80));
}

void MateoSaturationProAudioProcessorEditor::paint (Graphics& g)
{
    g.fillAll (Pal::bg);
}

void MateoSaturationProAudioProcessorEditor::paintRoot (Graphics& g)
{
    const auto all = Rectangle<float> (0.0f, 0.0f, (float) baseW, (float) baseH);
    // panel grafitowy z delikatną fakturą
    ColourGradient bg (Colour (0xff221d20), 0.0f, 0.0f, Colour (0xff0f0c0e), 0.0f, (float) baseH, false);
    g.setGradientFill (bg);
    g.fillRect (all);
    {
        Random rng (5);
        for (int i = 0; i < 260; ++i)
        {
            const float y = rng.nextFloat() * baseH;
            g.setColour (Colours::white.withAlpha (0.008f + rng.nextFloat() * 0.012f));
            g.drawHorizontalLine ((int) y, (float) kWood, (float) (baseW - kWood));
        }
    }
    drawWoodFrame (g, all, (float) kWood);

    // logo i nazwa
    const auto logo = Rectangle<float> ((float) rHeader.getX() + 2.0f, (float) rHeader.getY() + 2.0f, 52.0f, 52.0f);
    drawMLogo (g, logo, logoShine);
    g.setFont (uiFont (12.0f, true).withExtraKerningFactor (0.45f));
    g.setColour (Pal::accent2);
    g.drawText ("MATEO", Rectangle<float> (logo.getRight() + 10.0f, logo.getY() + 4.0f, 200.0f, 14.0f), Justification::left, false);
    g.setFont (uiFont (22.0f, true).withExtraKerningFactor (0.04f));
    ColourGradient tg (Colours::white, logo.getRight() + 10.0f, 0.0f, Pal::cream, logo.getRight() + 200.0f, 0.0f, false);
    g.setGradientFill (tg);
    g.drawText ("SATURATION PRO", Rectangle<float> (logo.getRight() + 9.0f, logo.getY() + 18.0f, 214.0f, 28.0f), Justification::left, false);

    // poświata przycisku AI
    if (aiGlow > 0.01f)
        drawGlow (g, aiButton.getBounds().toFloat(), Pal::accent.withAlpha (aiGlow), 8.0f);

    // linia podpowiedzi (interaktywna pomoc)
    auto helpArea = rHelp.toFloat();
    drawInsetPanel (g, helpArea, 4.0f);
    g.setColour (Pal::accent);
    g.fillEllipse (helpArea.getX() + 7.0f, helpArea.getCentreY() - 3.0f, 6.0f, 6.0f);
    g.setFont (uiFont (11.5f));
    g.setColour (Pal::text.withAlpha (0.8f));
    g.drawText (helpText, helpArea.withTrimmedLeft (20.0f).withTrimmedRight (170.0f), Justification::centredLeft, true);

    // latencja i sidechain
    g.setFont (uiFont (10.5f));
    g.setColour (Pal::textFaint);
    String info = PL ("Latencja: ") + String (proc.getLatencySamples()) + " smp";
    if (proc.sidechainActive.load()) info = "SC  |  " + info;
    g.drawText (info, helpArea.withTrimmedRight (8.0f), Justification::centredRight, false);

    // bypass - przyciemnienie
    if (proc.getBaseNorm (proc.table.idx.bypass) > 0.5f)
    {
        g.setColour (Colours::black.withAlpha (0.18f));
        g.fillRect (rDisplay.toFloat());
    }
}

void MateoSaturationProAudioProcessorEditor::updateHelpLine()
{
    auto* c = Desktop::getInstance().getMainMouseSource().getComponentUnderMouse();
    String t;
    while (c != nullptr && t.isEmpty())
    {
        if (! isParentOf (c)) break;
        if (auto* tc = dynamic_cast<TooltipClient*> (c)) t = tc->getTooltip();
        c = c->getParentComponent();
    }
    if (t.isEmpty()) t = PL ("Mateo Saturation Pro - wielopasmowa saturacja z modulacją. Najedź na element, aby zobaczyć podpowiedź.");
    t = t.replaceCharacter ('\n', ' ');
    if (t != helpText) { helpText = t; root.repaint (rHelp); }
}

void MateoSaturationProAudioProcessorEditor::timerCallback()
{
    const double now = Time::getMillisecondCounterHiRes();
    const float dt = jlimit (0.001f, 0.1f, (float) ((now - lastTime) * 0.001));
    lastTime = now;
    ctx.time += dt;

    for (size_t i = 0; i < ctx.animated.size(); ++i) ctx.animated[i]->tick (dt);

    // odblask logo co kilka sekund
    nextShine -= dt;
    if (nextShine <= 0.0f) { logoShine = 0.0f; nextShine = 7.0f; }
    if (logoShine >= 0.0f) { logoShine += dt * 0.9f; if (logoShine > 1.0f) logoShine = -1.0f; root.repaint (rHeader.withWidth (70)); }

    // pulsowanie AI
    const float target = proc.isAIThinking() || proc.analyzer.isRunning() ? 0.5f + 0.4f * std::sin (ctx.time * 6.0f) : 0.12f + 0.08f * std::sin (ctx.time * 1.5f);
    if (std::abs (target - aiGlow) > 0.005f) { aiGlow = target; root.repaint (aiButton.getBounds().expanded (12)); }

    undoButton.setEnabled (proc.undoManager.canUndo());
    redoButton.setEnabled (proc.undoManager.canRedo());
    if (presetName.getButtonText() != proc.presets.getCurrentName()) presetName.setButtonText (proc.presets.getCurrentName());
    if (midiLearn.getToggleState() != proc.midiLearnMode.load()) midiLearn.setToggleState (proc.midiLearnMode.load(), dontSendNotification);

    const int nb = roundToInt (proc.getReal (proc.table.idx.bands));
    if (ctx.selectedBand >= nb) ctx.selectBand (nb - 1);

    static int helpCounter = 0;
    if (++helpCounter % 6 == 0) { updateHelpLine(); root.repaint (rHelp); }
}

bool MateoSaturationProAudioProcessorEditor::keyPressed (const KeyPress& k)
{
    if (k == KeyPress ('z', ModifierKeys::commandModifier, 0)) { proc.undoManager.undo(); return true; }
    if (k == KeyPress ('z', ModifierKeys::commandModifier | ModifierKeys::shiftModifier, 0) || k == KeyPress ('y', ModifierKeys::commandModifier, 0))
    { proc.undoManager.redo(); return true; }
    return false;
}

void MateoSaturationProAudioProcessorEditor::dragOperationEnded (const DragAndDropTarget::SourceDetails&)
{
    ctx.draggingSource = false;
    root.repaint();
}

void MateoSaturationProAudioProcessorEditor::stepPreset (int d)
{
    const int n = proc.presets.getNumFactory();
    const auto cur = proc.presets.getCurrentName();
    int idx = -1;
    for (int i = 0; i < n; ++i) if (proc.presets.getFactory (i).name == cur) idx = i;
    idx = idx < 0 ? (d > 0 ? 0 : n - 1) : (idx + d + n) % n;
    proc.presets.loadFactory (idx);
}

void MateoSaturationProAudioProcessorEditor::showPresetMenu()
{
    PopupMenu m;
    auto& pm = proc.presets;
    for (auto& cat : pm.getCategories())
    {
        PopupMenu sub;
        for (int i = 0; i < pm.getNumFactory(); ++i)
            if (pm.getFactory (i).category == cat)
                sub.addItem (1 + i, pm.getFactory (i).name, true, pm.getFactory (i).name == pm.getCurrentName());
        m.addSubMenu (cat, sub);
    }
    const auto user = pm.getUserPresets();
    m.addSeparator();
    PopupMenu um;
    for (int i = 0; i < user.size(); ++i) um.addItem (1000 + i, user[i].getFileNameWithoutExtension());
    m.addSubMenu (PL ("Presety użytkownika"), um, ! user.isEmpty());
    m.addSeparator();
    m.addItem (2000, PL ("Zapisz preset jako..."));
    m.addItem (2001, PL ("Otwórz folder presetów"));
    m.addItem (2002, PL ("Ustawienia domyślne (Init)"));
    SafePointer<MateoSaturationProAudioProcessorEditor> safe (this);
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (&presetName), [safe, user] (int r)
    {
        if (safe == nullptr || r == 0) return;
        auto& p = safe->proc;
        if (r >= 1 && r < 1000) p.presets.loadFactory (r - 1);
        else if (r >= 1000 && r < 2000) p.presets.loadUser (user[r - 1000]);
        else if (r == 2000) safe->savePresetAs();
        else if (r == 2001) { PresetManager::getUserFolder().createDirectory(); PresetManager::getUserFolder().startAsProcess(); }
        else if (r == 2002) p.presets.resetToDefault();
    });
}

void MateoSaturationProAudioProcessorEditor::savePresetAs()
{
    auto* w = new AlertWindow ("Mateo Saturation Pro", PL ("Nazwa presetu:"), MessageBoxIconType::NoIcon);
    w->addTextEditor ("name", proc.presets.getCurrentName());
    w->addButton ("Zapisz", 1, KeyPress (KeyPress::returnKey));
    w->addButton ("Anuluj", 0, KeyPress (KeyPress::escapeKey));
    SafePointer<MateoSaturationProAudioProcessorEditor> safe (this);
    w->enterModalState (true, ModalCallbackFunction::create ([safe, w] (int res)
    {
        if (safe == nullptr || res != 1) return;
        const auto name = File::createLegalFileName (w->getTextEditorContents ("name").trim());
        if (name.isEmpty()) return;
        safe->proc.presets.saveUser (PresetManager::getUserFolder().getChildFile (name + PresetManager::fileExtension));
    }), true);
}

void MateoSaturationProAudioProcessorEditor::showSizeMenu()
{
    PopupMenu m;
    m.addSectionHeader (PL ("Rozmiar okna"));
    const StringArray names { "S (80%)", "M (100%)", "L (120%)", "XL (145%)" };
    for (int i = 0; i < 4; ++i) m.addItem (1 + i, names[i], true, proc.uiSize.load() == i);
    m.addItem (10, PL ("Pełny ekran / przywróć"));
    m.addSeparator();
    m.addItem (20, PL ("Akceleracja GPU (OpenGL)"), true, proc.getGpuEnabled());
    SafePointer<MateoSaturationProAudioProcessorEditor> safe (this);
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (&sizeButton), [safe] (int r)
    {
        if (safe == nullptr || r == 0) return;
        auto& e = *safe;
        if (r >= 1 && r <= 4) { e.proc.setUiSize (r - 1); e.setScale (kScales[r - 1]); }
        if (r == 10)
        {
            if (! e.preFullScreen.isEmpty()) { e.setSize (e.preFullScreen.getWidth(), e.preFullScreen.getHeight()); e.preFullScreen = {}; return; }
            e.preFullScreen = e.getBounds();
            if (auto* d = Desktop::getInstance().getDisplays().getDisplayForRect (e.getScreenBounds()))
            {
                const auto area = d->userArea;
                const float s = jmin ((float) area.getWidth() / baseW, (float) (area.getHeight() - 40) / baseH);
                e.setScale (s);
                if (auto* top = e.getTopLevelComponent()) top->setTopLeftPosition (area.getX(), area.getY());
            }
        }
        if (r == 20)
        {
            const bool on = ! e.proc.getGpuEnabled();
            e.proc.setGpuEnabled (on);
            if (on) e.gl.attachTo (e); else e.gl.detach();
        }
    });
}

// ---- dla testów -------------------------------------------------------------------------------
void MateoSaturationProAudioProcessorEditor::renderFrames (int n)
{
    for (int i = 0; i < n; ++i) timerCallback();
}

void MateoSaturationProAudioProcessorEditor::openAIPanelForScreenshot()
{
    aiPanel.open();
    aiPanel.start();
}
