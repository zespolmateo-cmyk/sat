#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace msp;

MateoSaturationProAudioProcessor::MateoSaturationProAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",     juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output",    juce::AudioChannelSet::stereo(), true)
                          .withInput  ("Sidechain", juce::AudioChannelSet::stereo(), false)),
      table (ParamTable::get()),
      apvts (*this, &undoManager, "MateoSaturationPro", table.createLayout()),
      modTree (apvts.state, &undoManager),
      presets (apvts, &undoManager),
      engine (table)
{
    for (int i = 0; i < table.size(); ++i)
        params.push_back (apvts.getParameter (table[i].id));
    baseNorm.assign ((size_t) table.size(), 0.0f);
    bypassParam = apvts.getParameter (GP::bypass);
    for (auto& c : ccToParam) c.store (-1);

    modTree.get();
    apvts.state.addListener (this);
    addListener (this);
    presets.setCurrentName ("Default");
    rebuildModConfig();
    startTimerHz (30);
}

MateoSaturationProAudioProcessor::~MateoSaturationProAudioProcessor()
{
    stopTimer();
    removeListener (this);
    apvts.state.removeListener (this);
    aiPool.removeAllJobs (true, 10000);
}

bool MateoSaturationProAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    if (layouts.getMainInputChannelSet() != out) return false;
    if (layouts.inputBuses.size() > 1)
    {
        const auto sc = layouts.getChannelSet (true, 1);
        if (! sc.isDisabled() && sc != juce::AudioChannelSet::mono() && sc != juce::AudioChannelSet::stereo()) return false;
    }
    return true;
}

void MateoSaturationProAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    prepared = false;
    currentRate = sampleRate;
    engine.prepare (sampleRate, samplesPerBlock);
    analyzer.prepare (sampleRate);
    rebuildModConfig();
    {
        const juce::SpinLock::ScopedLockType sl (modLock);
        engine.mod.setConfig (pendingMod);
        modPending = false;
    }
    updateLinearPhaseFilters (true);
    const int hq = juce::roundToInt (getReal (table.idx.hq));
    const bool lin = getBaseNorm (table.idx.linear) > 0.5f;
    setLatencySamples (engine.getLatency (hq, lin));
    prepared = true;
}

void MateoSaturationProAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    if (! prepared.load (std::memory_order_relaxed)) { buffer.clear(); return; }
    auto mainIn = getBusBuffer (buffer, true, 0);
    const int nCh = juce::jmin (2, mainIn.getNumChannels());
    if (nCh == 0 || n == 0) return;

    // nowa konfiguracja modulacji z wątku GUI
    if (modPending.load (std::memory_order_acquire))
    {
        const juce::SpinLock::ScopedTryLockType sl (modLock);
        if (sl.isLocked()) { engine.mod.setConfig (pendingMod); modPending = false; }
    }

    // MIDI learn / mapowanie CC
    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        if (! m.isController()) continue;
        const int cc = m.getControllerNumber();
        const int target = learnTarget.load();
        int idx = -1; float val = 0.0f;
        if (target >= 0 && midiLearnMode.load()) { idx = -2 - cc; val = (float) target; }
        else if (ccToParam[cc].load() >= 0)      { idx = ccToParam[cc].load(); val = (float) m.getControllerValue() / 127.0f; }
        if (idx != -1)
        {
            int s1, n1, s2, n2;
            ccFifo.prepareToWrite (1, s1, n1, s2, n2);
            if (n1 > 0) ccEvents[(size_t) s1] = { idx, val };
            else if (n2 > 0) ccEvents[(size_t) s2] = { idx, val };
            ccFifo.finishedWrite (n1 + n2);
        }
    }

    // informacje z hosta (tempo dla LFO)
    HostInfo host;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto bpm = pos->getBpm()) host.bpm = *bpm;
            if (auto ppq = pos->getPpqPosition()) host.ppq = *ppq;
            host.playing = pos->getIsPlaying();
        }

    for (size_t i = 0; i < params.size(); ++i) baseNorm[i] = params[i]->getValue();

    // sidechain
    const float* sc[2] = { nullptr, nullptr };
    int scCh = 0;
    if (getBusCount (true) > 1 && getBus (true, 1)->isEnabled())
    {
        auto scBuf = getBusBuffer (buffer, true, 1);
        scCh = juce::jmin (2, scBuf.getNumChannels());
        for (int ch = 0; ch < scCh; ++ch) sc[ch] = scBuf.getReadPointer (ch);
    }
    sidechainActive.store (scCh > 0, std::memory_order_relaxed);

    // AI: nasłuch wejścia
    if (analyzer.isRunning())
        analyzer.process (mainIn.getReadPointer (0), mainIn.getReadPointer (nCh > 1 ? 1 : 0), n);

    float* io[2] = { mainIn.getWritePointer (0), nCh > 1 ? mainIn.getWritePointer (1) : nullptr };
    engine.process (io, nCh, n, sc, scCh, &midi, host, baseNorm.data());

    for (int ch = nCh; ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, n);
}

void MateoSaturationProAudioProcessor::setReal (int index, float real)
{
    auto* p = params[(size_t) index];
    p->beginChangeGesture();
    p->setValueNotifyingHost (p->convertTo0to1 (real));
    p->endChangeGesture();
}

// ---- wątek GUI: modulacja, opóźnienie, filtry liniowe, MIDI learn --------------------------------
void MateoSaturationProAudioProcessor::rebuildModConfig()
{
    auto cfg = buildModConfig (modTree.get(), table);
    const juce::SpinLock::ScopedLockType sl (modLock);
    pendingMod = cfg;
    modPending = true;
    modDirty = false;
}

void MateoSaturationProAudioProcessor::updateLinearPhaseFilters (bool force)
{
    const bool lin = getBaseNorm (table.idx.linear) > 0.5f;
    if (! lin && ! force) { lastLinear = false; return; }
    for (int x = 0; x < kMaxXovers; ++x)
    {
        const float f = engine.xoverEff[x].load();
        const int slope = juce::roundToInt (getReal (table.idx.xSlope[x]));
        if (force || lin != lastLinear || slope != lastXoverSlope[x] || std::abs (f - lastXoverFreq[x]) > f * 0.004f)
        {
            engine.xover.loadLinearPhaseFilter (x, f, slope);
            lastXoverFreq[x] = f;
            lastXoverSlope[x] = slope;
        }
    }
    lastLinear = lin;
}

void MateoSaturationProAudioProcessor::timerCallback()
{
    if (modDirty) rebuildModConfig();

    if (prepared.load())
    {
        const int hq = juce::roundToInt (getReal (table.idx.hq));
        const bool lin = getBaseNorm (table.idx.linear) > 0.5f;
        const int lat = engine.getLatency (hq, lin);
        if (lat != getLatencySamples()) setLatencySamples (lat);
        updateLinearPhaseFilters (false);
    }

    // zdarzenia CC
    int s1, n1, s2, n2;
    ccFifo.prepareToRead (ccFifo.getNumReady(), s1, n1, s2, n2);
    auto handle = [this] (const std::pair<int, float>& e)
    {
        if (e.first <= -2)
        {
            const int cc = -2 - e.first, target = (int) e.second;
            for (auto& c : ccToParam) if (c.load() == target) c.store (-1);
            ccToParam[cc].store (target);
            learnTarget.store (-1);
            writeMidiLearnToState();
        }
        else if (juce::isPositiveAndBelow (e.first, (int) params.size()))
            params[(size_t) e.first]->setValueNotifyingHost (e.second);
    };
    for (int i = 0; i < n1; ++i) handle (ccEvents[(size_t) (s1 + i)]);
    for (int i = 0; i < n2; ++i) handle (ccEvents[(size_t) (s2 + i)]);
    ccFifo.finishedRead (n1 + n2);
}

void MateoSaturationProAudioProcessor::clearMidiLearn (int paramIndex)
{
    for (auto& c : ccToParam) if (c.load() == paramIndex) c.store (-1);
    writeMidiLearnToState();
}

void MateoSaturationProAudioProcessor::clearAllMidiLearn()
{
    for (auto& c : ccToParam) c.store (-1);
    writeMidiLearnToState();
}

int MateoSaturationProAudioProcessor::getMidiCCFor (int paramIndex) const
{
    for (int cc = 0; cc < 128; ++cc) if (ccToParam[cc].load() == paramIndex) return cc;
    return -1;
}

void MateoSaturationProAudioProcessor::writeMidiLearnToState()
{
    auto ml = apvts.state.getChildWithName ("MIDILEARN");
    if (! ml.isValid()) { ml = juce::ValueTree ("MIDILEARN"); apvts.state.appendChild (ml, nullptr); }
    ml.removeAllProperties (nullptr);
    for (int cc = 0; cc < 128; ++cc)
        if (const int p = ccToParam[cc].load(); p >= 0)
            ml.setProperty ("cc" + juce::String (cc), table[p].id, nullptr);
}

void MateoSaturationProAudioProcessor::readMidiLearnFromState()
{
    for (auto& c : ccToParam) c.store (-1);
    auto ml = apvts.state.getChildWithName ("MIDILEARN");
    for (int i = 0; i < ml.getNumProperties(); ++i)
    {
        const auto name = ml.getPropertyName (i).toString();
        const int cc = name.substring (2).getIntValue();
        const int p = table.indexOf (ml.getProperty (ml.getPropertyName (i)).toString());
        if (juce::isPositiveAndBelow (cc, 128) && p >= 0) ccToParam[cc].store (p);
    }
}

// ---- UI -----------------------------------------------------------------------------------------
bool MateoSaturationProAudioProcessor::defaultGpu()
{
   #if JUCE_WINDOWS
    return true;
   #else
    return false;
   #endif
}

void MateoSaturationProAudioProcessor::setGpuEnabled (bool on)
{
    auto ui = apvts.state.getChildWithName ("UI");
    if (! ui.isValid()) { ui = juce::ValueTree ("UI"); apvts.state.appendChild (ui, nullptr); }
    ui.setProperty ("gpu", on, nullptr);
}

void MateoSaturationProAudioProcessor::setUiSize (int s)
{
    uiSize.store (juce::jlimit (0, 3, s));
    auto ui = apvts.state.getChildWithName ("UI");
    if (! ui.isValid()) { ui = juce::ValueTree ("UI"); apvts.state.appendChild (ui, nullptr); }
    ui.setProperty ("size", uiSize.load(), nullptr);
}

// ---- AI -----------------------------------------------------------------------------------------
void MateoSaturationProAudioProcessor::launchAI (AnalysisResult result, int target, int character)
{
    if (aiThinking.exchange (true)) return;
    aiReady = false;
    aiProgress = 0.05f;
    aiPool.addJob ([this, r = std::move (result), target, character]
    {
        auto s = SatAI::suggest (r, target, character, &aiProgress);
        {
            const juce::ScopedLock sl (aiLock);
            aiSuggestion = std::move (s);
        }
        aiReady = true;
        aiThinking = false;
    });
}

bool MateoSaturationProAudioProcessor::takeAISuggestion (SatAI::Suggestion& out)
{
    if (! aiReady.exchange (false)) return false;
    const juce::ScopedLock sl (aiLock);
    out = aiSuggestion;
    return true;
}

void MateoSaturationProAudioProcessor::applyAISuggestion (const SatAI::Suggestion& s)
{
    aiBackup = apvts.copyState();
    presets.applyValues (s.values, nullptr, true);
    presets.setCurrentName (s.name);
}

void MateoSaturationProAudioProcessor::undoAI()
{
    if (! aiBackup.isValid()) return;
    std::map<juce::String, float> values;
    for (auto c : aiBackup)
        if (c.hasType ("PARAM")) values[c.getProperty ("id").toString()] = (float) c.getProperty ("value");
    presets.applyValues (values, nullptr, false);
    presets.setCurrentName (aiBackup.getProperty ("presetName", "Default").toString());
    aiBackup = {};
}

// ---- A/B ------------------------------------------------------------------------------------------
void MateoSaturationProAudioProcessor::selectAB (int slot)
{
    slot = juce::jlimit (0, 1, slot);
    if (slot == abSlot) return;
    abState[abSlot] = apvts.copyState();
    abSlot = slot;
    if (! abState[slot].isValid()) return;          // pierwszy raz: B = kopia A

    std::map<juce::String, float> values;
    for (auto c : abState[slot])
        if (c.hasType ("PARAM")) values[c.getProperty ("id").toString()] = (float) c.getProperty ("value");
    auto mod = abState[slot].getChildWithName (ModIds::mod);
    presets.applyValues (values, mod.isValid() ? &mod : nullptr, false);
    presets.setCurrentName (abState[slot].getProperty ("presetName", "Default").toString());
}

void MateoSaturationProAudioProcessor::copyAB()
{
    abState[1 - abSlot] = apvts.copyState();
}

// ---- stan ------------------------------------------------------------------------------------------
void MateoSaturationProAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    writeMidiLearnToState();
    auto state = apvts.copyState();
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void MateoSaturationProAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
            modTree.get();
            readMidiLearnFromState();
            const auto ui = apvts.state.getChildWithName ("UI");
            uiSize.store (juce::jlimit (0, 3, (int) ui.getProperty ("size", 1)));
            undoManager.clearUndoHistory();
            modDirty = true;
            rebuildModConfig();
        }
}

juce::AudioProcessorEditor* MateoSaturationProAudioProcessor::createEditor()
{
    return new MateoSaturationProAudioProcessorEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new MateoSaturationProAudioProcessor();
}
