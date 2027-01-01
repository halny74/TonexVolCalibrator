#include "PluginEditor.h"
#include <cmath>

static juce::String fmt (double v) { return v <= -70.0 ? juce::String ("--.-") : juce::String (v, 1); }

BlockParamsPopup::BlockParamsPopup (TonexMidi::BlockIndex blockIdx,
                                     std::function<void (int cc, int val)> sendCcFn,
                                     const ThemePalette& pal)
    : block (blockIdx), sendCc (std::move (sendCcFn)), palette (pal)
{
    const TonexMidi::BlockSubParam* params = nullptr;
    count = TonexMidi::getBlockSubParams (block, params);

    for (int i = 0; i < count; ++i)
    {
        auto& lbl = labels[(size_t) i];
        lbl.setText (params[i].name, juce::dontSendNotification);
        lbl.setColour (juce::Label::textColourId, palette.textMain);
        lbl.setFont (juce::FontOptions (11.5f, juce::Font::bold));
        addAndMakeVisible (lbl);

        auto& sl = sliders[(size_t) i];
        sl.setSliderStyle (juce::Slider::LinearHorizontal);
        sl.setTextBoxStyle (juce::Slider::TextBoxRight, false, 76, 20);
        sl.setColour (juce::Slider::textBoxTextColourId, palette.textMain);
        sl.setColour (juce::Slider::textBoxBackgroundColourId, palette.buttonBg);
        sl.setColour (juce::Slider::textBoxOutlineColourId, palette.panelBorder);
        sl.setColour (juce::Slider::trackColourId, palette.accent);
        sl.setColour (juce::Slider::backgroundColourId, palette.panelBorder);
        sl.setColour (juce::Slider::thumbColourId, palette.accent);

        const int c = params[i].cc; // listy wyboru maja wlasny zakres
        const bool position = (c == 13 || c == 22 || c == 31);
        sl.setRange (0, c == 33 ? 4 : c == 85 ? 5 : c == 3 ? 1 : 127, position ? 127 : 1);

        sl.textFromValueFunction = [c] (double v) -> juce::String
        {
            const double norm = v / 127.0;
            switch (c)
            {
                // NOISE GATE
                case 15: return juce::String (-100.0 + norm * 100.0, 0) + " dB";
                case 16: return juce::String (5.0 + norm * 495.0, 0) + " ms";
                case 17: return juce::String (-20.0 + norm * 120.0, 0) + " dB";
                case 13: return v >= 64.0 ? "POST" : "FIRST";

                // COMP
                case 19: return juce::String (0.0 - norm * 40.0, 0) + " dB";
                case 20: return juce::String (-30.0 + norm * 40.0, 0) + " dB";
                case 21: return juce::String (1.0 + norm * 50.0, 0) + " ms";
                case 22: return v >= 64.0 ? "POST" : "PRE";

                // DELAY
                case 3:  return (int) v == 0 ? "DIGITAL" : "TAPE";
                case 5:  return juce::String (norm * 1000.0, 0) + " ms";
                case 6:  return juce::String (norm * 100.0, 0) + " %";
                case 8:  return juce::String (norm * 100.0, 0) + " %";

                // REVERB
                case 85:
                {
                    static const char* revTypes[] = { "SPR 1", "SPR 2", "SPR 3", "SPR 4", "ROOM", "PLATE" };
                    return revTypes[juce::jlimit (0, 5, (int) v)];
                }
                case 76: return juce::String (norm * 1000.0, 0);
                case 77: return juce::String (norm * 500.0, 0) + " ms";
                case 79: return juce::String (norm * 100.0, 0) + " %";

                // MODULATION
                case 33:
                {
                    static const char* modTypes[] = { "CHORUS", "TREM", "PHASER", "FLANGER", "ROTARY" };
                    return modTypes[juce::jlimit (0, 4, (int) v)];
                }
                case 35: return juce::String (0.10 + norm * 9.90, 2) + " Hz";
                case 36: return juce::String (norm * 100.0, 0) + " %";
                case 31: return v >= 64.0 ? "POST" : "PRE";

                default: return juce::String ((int) v);
            }
        };

        sl.setValue (params[i].defaultVal, juce::dontSendNotification);
        const int cc = params[i].cc;
        sl.onValueChange = [this, cc, &sl]
        {
            if (sendCc) sendCc (cc, (int) sl.getValue());
        };
        addAndMakeVisible (sl);
    }
    setSize (320, 44 + count * 34);
}

void BlockParamsPopup::paint (juce::Graphics& g)
{
    g.fillAll (palette.panelBg);
    g.setColour (palette.panelBorder);
    g.drawRect (getLocalBounds(), 1);
    g.setColour (palette.textMain);
    g.setFont (juce::FontOptions (12.5f, juce::Font::bold));
    g.drawText (juce::String (TonexMidi::blocks[(int) block].name) + " - MIDI CC",
                12, 8, getWidth() - 24, 22, juce::Justification::centredLeft);
}

void BlockParamsPopup::resized()
{
    for (int i = 0; i < count; ++i)
    {
        const int y = 38 + i * 34;
        labels[(size_t) i].setBounds  (12, y, 92, 24);
        sliders[(size_t) i].setBounds (108, y, getWidth() - 120, 24);
    }
}

TonexVolCalibratorAudioProcessorEditor::TonexVolCalibratorAudioProcessorEditor (TonexVolCalibratorAudioProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    for (auto* b : { &skinWhiteBtn, &skinBlackBtn, &skinSilverBtn })
        addAndMakeVisible (*b);
    skinWhiteBtn.onClick  = [this] { applyTheme (SkinTheme::White); };
    skinBlackBtn.onClick  = [this] { applyTheme (SkinTheme::Black); };
    skinSilverBtn.onClick = [this] { applyTheme (SkinTheme::Silver); };

    addAndMakeVisible (measureButton);
    addAndMakeVisible (refButton);
    addAndMakeVisible (matchButton);
    addAndMakeVisible (renamePresetBtn);
    addAndMakeVisible (midiBox);
    addAndMakeVisible (channelBox);
    addAndMakeVisible (inputBox);

    renamePresetBtn.onClick = [this]
    {
        if (currentPreset < 0) { status = "Najpierw odbierz PC z pedalu"; return; }
        juce::Component::SafePointer<TonexVolCalibratorAudioProcessorEditor> safe (this);
        auto* dlg = new juce::AlertWindow ("Nazwa presetu (" + TonexMidi::formatBankPreset (currentPreset) + ")",
                                            "TONEX nie wysyla nazw presetow po MIDI - mozesz je tu zapisac:",
                                            juce::MessageBoxIconType::NoIcon);
        juce::Component::SafePointer<juce::AlertWindow> safeDlg (dlg);
        const int presetIdx = currentPreset;
        dlg->addTextEditor ("name", proc.getPresetLabel (presetIdx).fromFirstOccurrenceOf (" - ", false, false));
        dlg->addButton ("Zapisz", 1, juce::KeyPress (juce::KeyPress::returnKey));
        dlg->addButton ("Anuluj", 0, juce::KeyPress (juce::KeyPress::escapeKey));
        dlg->enterModalState (true, juce::ModalCallbackFunction::create ([safe, safeDlg, presetIdx] (int res)
        {
            if (res == 1 && safe != nullptr && safeDlg != nullptr)
                safe->proc.setPresetLabel (presetIdx, safeDlg->getTextEditorContents ("name"));
        }), true);
    };

    measureButton.onClick = [this] { stopMatch ({}); proc.toggleMeasure(); };
    refButton.onClick = [this]
    {
        if (matching || proc.isMeasuring()) return;
        const double l = proc.measuredLufs();
        if (l > -70.0)
        {
            proc.refLufs.store ((float) l);
            proc.refRms.store ((float) proc.measuredRms());
            status = "Zapisano wzorzec";
        }
    };
    matchButton.onClick = [this] { matching ? stopMatch ("Przerwano") : startMatch(); };

    devices = juce::MidiOutput::getAvailableDevices();
    for (int i = 0; i < devices.size(); ++i) midiBox.addItem (devices[i].name, i + 1);
    midiBox.setTextWhenNothingSelected ("Wyjscie MIDI (Tonex)");
    midiBox.onChange = [this]
    {
        stopMatch ({});
        midi.reset();
        const int idx = midiBox.getSelectedId() - 1;
        if (idx >= 0 && idx < devices.size())
            midi = juce::MidiOutput::openDevice (devices[idx].identifier);
        status = midi != nullptr ? "MIDI polaczone" : "Nie mozna otworzyc MIDI";
    };

    for (int i = 1; i <= 16; ++i) channelBox.addItem ("Kanal " + juce::String (i), i);
    channelBox.setSelectedId (proc.midiChannel.load(), juce::dontSendNotification);
    channelBox.onChange = [this]
    {
        proc.midiChannel.store (juce::jlimit (1, 16, channelBox.getSelectedId()));
    };

    inputs = juce::MidiInput::getAvailableDevices();
    for (int i = 0; i < inputs.size(); ++i) inputBox.addItem (inputs[i].name, i + 1);
    inputBox.setTextWhenNothingSelected ("Wejscie MIDI (z Toneksa)");
    inputBox.onChange = [this]
    {
        stopMatch ({});
        if (midiIn != nullptr) { midiIn->stop(); midiIn.reset(); }
        const int idx = inputBox.getSelectedId() - 1;
        if (idx >= 0 && idx < inputs.size())
        {
            midiIn = juce::MidiInput::openDevice (inputs[idx].identifier, this);
            if (midiIn != nullptr) midiIn->start();
        }
        status = midiIn != nullptr ? "Nasluchuje Toneksa" : "Nie mozna otworzyc wejscia MIDI";
    };

    for (int i = 0; i < TonexMidi::NumParams; ++i)
    {
        auto& k = paramKnobs[(size_t) i];
        k.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        k.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        k.setRange (0, 127, 1);
        k.setLookAndFeel (&knobLnf);
        const int initVal = proc.paramValues[i].load();
        k.setValue (initVal, juce::dontSendNotification);
        k.onValueChange = [this, i]
        {
            const int v = (int) paramKnobs[(size_t) i].getValue();
            proc.paramValues[i].store (v, std::memory_order_relaxed);
            paramValueLabels[(size_t) i].setText (juce::String (v * 10.0 / 127.0, 1), juce::dontSendNotification);

            if (i == TonexMidi::ModelVol)
            {
                volumeKnown = true;
                matchDone = false;
                stopMatch ("Recznie");
            }
            sendCc (TonexMidi::params[i].cc, v);
        };
        addAndMakeVisible (k);

        auto& lbl = paramLabels[(size_t) i];
        lbl.setText (TonexMidi::params[i].name, juce::dontSendNotification);
        lbl.setFont (juce::FontOptions (11.5f, juce::Font::bold));
        lbl.setJustificationType (juce::Justification::centred);
        addAndMakeVisible (lbl);

        auto& valLbl = paramValueLabels[(size_t) i];
        valLbl.setText (juce::String (initVal * 10.0 / 127.0, 1), juce::dontSendNotification);
        valLbl.setFont (juce::FontOptions (11.5f, juce::Font::bold));
        valLbl.setJustificationType (juce::Justification::centred);
        addAndMakeVisible (valLbl);
    }

    for (int i = 0; i < TonexMidi::NumBlocks; ++i)
    {
        auto& btn = blockButtons[(size_t) i];
        btn.setButtonText (TonexMidi::blocks[i].name);
        btn.setClickingTogglesState (true);
        btn.setToggleState (proc.blockStates[i].load(), juce::dontSendNotification);
        btn.onClick = [this, i]
        {
            const bool on = blockButtons[(size_t) i].getToggleState();
            proc.blockStates[i].store (on, std::memory_order_relaxed);
            sendCc (TonexMidi::blocks[i].cc, on ? 127 : 0);
        };
        addAndMakeVisible (btn);

        auto& gear = blockGearButtons[(size_t) i];
        gear.setButtonText (juce::String::charToString (0x2699));
        gear.onClick = [this, i] { openBlockPopup (static_cast<TonexMidi::BlockIndex> (i)); };
        addAndMakeVisible (gear);
    }

    addAndMakeVisible (syncButton);
    syncButton.onClick = [this]
    {
        juce::Component::SafePointer<TonexVolCalibratorAudioProcessorEditor> safe (this);
        juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::WarningIcon, "SYNC",
            "Nadpisze parametry aktualnego presetu wartosciami z okna. Kontynuowac?", "Wyslij", "Anuluj", this,
            juce::ModalCallbackFunction::create ([safe] (int ok)
            {
                if (ok == 0 || safe == nullptr) return;
                safe->sendAll();
            }));
    };

    addAndMakeVisible (resetChainButton);
    resetChainButton.onClick = [this]
    {
        juce::Component::SafePointer<TonexVolCalibratorAudioProcessorEditor> safe (this);
        juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::WarningIcon, "RESET CHAIN",
            "Wylaczy wszystkie bloki efektow w presecie. Kontynuowac?", "Wyslij", "Anuluj", this,
            juce::ModalCallbackFunction::create ([safe] (int ok)
            {
                if (ok == 0 || safe == nullptr) return;
                safe->resetChain();
            }));
    };

    addAndMakeVisible (drawerButton);
    drawerButton.setClickingTogglesState (true);
    drawerButton.onClick = [this]
    {
        drawerOpen = drawerButton.getToggleState();
        drawerButton.setButtonText (drawerOpen ? "MIDI / FX <<" : "MIDI / FX >>");
        setSize (drawerOpen ? 980 : 496, 560);
        resized();
        repaint();
    };

    applyTheme (static_cast<SkinTheme> (proc.skinTheme.load()));
    setSize (496, 560);
    startTimerHz (20);
}

TonexVolCalibratorAudioProcessorEditor::~TonexVolCalibratorAudioProcessorEditor()
{
    stopTimer();
    activeCallout.reset();
    for (auto& k : paramKnobs) k.setLookAndFeel (nullptr);
    if (midiIn != nullptr) { midiIn->stop(); midiIn.reset(); }
    midi.reset();
}

juce::Font TonexVolCalibratorAudioProcessorEditor::getLcdFont (float height)
{
    for (const auto& candidate : { "DSEG7 Classic", "DS-Digital", "Quartz MS", "Consolas" })
    {
        juce::Font f (juce::FontOptions (candidate, height, juce::Font::bold));
        if (f.getTypefaceName().containsIgnoreCase (candidate) || juce::String (candidate) == "Consolas")
            return f;
    }
    return juce::Font (juce::FontOptions (height, juce::Font::bold));
}

void TonexVolCalibratorAudioProcessorEditor::openBlockPopup (TonexMidi::BlockIndex idx)
{
    const auto pal = getPalette (static_cast<SkinTheme> (proc.skinTheme.load()));
    auto content = std::make_unique<BlockParamsPopup> (idx, [this] (int cc, int v) { sendCc (cc, v); }, pal);
    auto target = blockGearButtons[(size_t) idx].getScreenBounds();
    juce::CallOutBox::launchAsynchronously (std::move (content), target, nullptr);
}

void TonexVolCalibratorAudioProcessorEditor::applyTheme (SkinTheme newTheme)
{
    proc.skinTheme.store (static_cast<int> (newTheme), std::memory_order_relaxed);
    const auto pal = getPalette (newTheme);
    knobLnf.palette = pal;

    for (auto& lbl : paramLabels)      lbl.setColour (juce::Label::textColourId, pal.textMain);
    for (auto& val : paramValueLabels) val.setColour (juce::Label::textColourId, pal.textSub);

    auto styleBtn = [&] (juce::TextButton& b, bool isPrimary = false)
    {
        b.setColour (juce::TextButton::buttonColourId, isPrimary ? pal.accent : pal.buttonBg);
        b.setColour (juce::TextButton::textColourOffId, isPrimary ? juce::Colours::white : pal.buttonText);
        b.setColour (juce::TextButton::buttonOnColourId, pal.accent);
        b.setColour (juce::TextButton::textColourOnId, juce::Colours::white);
    };

    styleBtn (measureButton);
    styleBtn (refButton);
    styleBtn (matchButton, true);
    styleBtn (renamePresetBtn);
    styleBtn (syncButton);
    styleBtn (resetChainButton);
    styleBtn (drawerButton);

    for (auto& b : blockButtons)     styleBtn (b);
    for (auto& g : blockGearButtons) styleBtn (g);

    skinWhiteBtn.setColour (juce::TextButton::buttonColourId, juce::Colour (0xfff4f5f7));
    skinWhiteBtn.setColour (juce::TextButton::textColourOffId, juce::Colour (0xff111827));
    skinBlackBtn.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff1b1e24));
    skinBlackBtn.setColour (juce::TextButton::textColourOffId, juce::Colour (0xfff3f4f6));
    skinSilverBtn.setColour (juce::TextButton::buttonColourId, juce::Colour (0xffc8cdd5));
    skinSilverBtn.setColour (juce::TextButton::textColourOffId, juce::Colour (0xff111827));

    for (auto* cb : { &midiBox, &channelBox, &inputBox })
    {
        cb->setColour (juce::ComboBox::backgroundColourId, pal.buttonBg);
        cb->setColour (juce::ComboBox::textColourId, pal.textMain);
        cb->setColour (juce::ComboBox::outlineColourId, pal.panelBorder);
    }

    repaint();
}

void TonexVolCalibratorAudioProcessorEditor::handleIncomingMidiMessage (juce::MidiInput*, const juce::MidiMessage& m)
{
    const auto* d = m.getRawData();
    if (d[0] == 0xF8 || d[0] == 0xFE) return;

    lastRxStatus.store (d[0], std::memory_order_relaxed);
    lastRxD1.store (m.getRawDataSize() > 1 ? d[1] : 0, std::memory_order_relaxed);
    lastRxD2.store (m.getRawDataSize() > 2 ? d[2] : 0, std::memory_order_relaxed);
    rxCount.fetch_add (1, std::memory_order_relaxed);

    MidiEvt evt { 0, 0, 0 };
    if (m.isProgramChange())
        evt = { 1, m.getProgramChangeNumber(), 0 };
    else if (m.isController())
        evt = { 2, m.getControllerNumber(), m.getControllerValue() };
    else
        return;

    const juce::ScopedLock sl (midiQueueLock);
    const int next = (queueHead + 1) % (int) midiQueue.size();
    if (next != queueTail)
    {
        midiQueue[(size_t) queueHead] = evt;
        queueHead = next;
    }
}

void TonexVolCalibratorAudioProcessorEditor::timerCallback()
{
    // Odbierz wszystkie oczekujace komunikaty MIDI (nie gubi CC przychodzacych tuz po PC)
    while (true)
    {
        MidiEvt evt { 0, 0, 0 };
        {
            const juce::ScopedLock sl (midiQueueLock);
            if (queueTail == queueHead) break;
            evt = midiQueue[(size_t) queueTail];
            queueTail = (queueTail + 1) % (int) midiQueue.size();
        }

        if (evt.type == 1)
        {
            const int pc = bankMsb * 128 + evt.d1;
            stopMatch ({});
            matchDone = false;
            currentPreset = pc;
            proc.restartMeasure();

            volumeKnown = false;
            status = proc.getPresetLabel (pc) + ", mierze...";
        }
        else if (evt.type == 2 && evt.d1 == 0)
        {
            bankMsb = evt.d2;
        }
        else if (evt.type == 2 && ! matching)
        {
            const int ccNum = evt.d1;
            const int ccVal = evt.d2;

            for (int i = 0; i < TonexMidi::NumParams; ++i)
            {
                if (TonexMidi::params[i].cc == ccNum)
                {
                    paramKnobs[(size_t) i].setValue (ccVal, juce::dontSendNotification);
                    paramValueLabels[(size_t) i].setText (juce::String (ccVal * 10.0 / 127.0, 1), juce::dontSendNotification);
                    proc.paramValues[i].store (ccVal, std::memory_order_relaxed);
                    if (i == TonexMidi::ModelVol)
                    {
                        volumeKnown = true;
                    }
                }
            }
            for (int i = 0; i < TonexMidi::NumBlocks; ++i)
            {
                if (TonexMidi::blocks[i].cc == ccNum)
                {
                    const bool on = (ccVal >= 64);
                    blockButtons[(size_t) i].setToggleState (on, juce::dontSendNotification);
                    proc.blockStates[i].store (on, std::memory_order_relaxed);
                }
            }
        }
    }

    measureButton.setButtonText (proc.isMeasuring() ? "STOP" : "START");
    if (matching) matchStep();
    matchButton.setButtonText (matching ? "PRZERWIJ" : "DOPASUJ MODEL.VOL");
    repaint();
}

void TonexVolCalibratorAudioProcessorEditor::sendAll()
{
        for (int i = 0; i < TonexMidi::NumParams; ++i)
            sendCc (TonexMidi::params[i].cc, (int) paramKnobs[(size_t) i].getValue());
        for (int i = 0; i < TonexMidi::NumBlocks; ++i)
            sendCc (TonexMidi::blocks[i].cc, blockButtons[(size_t) i].getToggleState() ? 127 : 0);
        status = "Wyslano SYNC do Toneksa";
}

void TonexVolCalibratorAudioProcessorEditor::resetChain()
{
        for (int i = 0; i < TonexMidi::NumBlocks; ++i)
        {
            blockButtons[(size_t) i].setToggleState (false, juce::dontSendNotification);
            proc.blockStates[i].store (false, std::memory_order_relaxed);
            sendCc (TonexMidi::blocks[i].cc, 0);
        }
        status = "Wylaczono wszystkie bloki FX";
}

void TonexVolCalibratorAudioProcessorEditor::sendCc (int cc, int value)
{
    const int v = juce::jlimit (0, 127, value);
    lastTxText = TonexMidi::getCcName (cc) + " = " + juce::String (v * 10.0 / 127.0, 1);
    if (midi != nullptr)
        midi->sendMessageNow (juce::MidiMessage::controllerEvent (proc.midiChannel.load(), cc, v));
}

void TonexVolCalibratorAudioProcessorEditor::sendVolume (int value)
{
    sendCc (TonexMidi::params[TonexMidi::ModelVol].cc, value);
}

void TonexVolCalibratorAudioProcessorEditor::startMatch()
{
    if (midi == nullptr)              { status = "Najpierw wybierz MIDI"; return; }
    if (proc.refLufs.load() <= -70.f) { status = "Najpierw zapisz wzorzec"; return; }
    if (proc.isMeasuring()) proc.toggleMeasure();

    matching = true; matchDone = false; iteration = 0; previousValue = -1; dbPerStep = 0.3;
    auto& volKnob = paramKnobs[TonexMidi::ModelVol];
    if (! volumeKnown) volKnob.setValue (64, juce::dontSendNotification);
    volumeKnown = true;
    sendVolume ((int) volKnob.getValue());
    startedAt = juce::Time::getMillisecondCounterHiRes();
    status = "Graj rowno...";
}

void TonexVolCalibratorAudioProcessorEditor::stopMatch (const juce::String& message)
{
    if (matching && proc.isMeasuring()) proc.toggleMeasure();
    matching = false;
    if (message.isNotEmpty()) status = message;
}

void TonexVolCalibratorAudioProcessorEditor::matchStep()
{
    const double elapsed = juce::Time::getMillisecondCounterHiRes() - startedAt;
    if (elapsed < 700) return;
    if (! proc.isMeasuring()) { proc.toggleMeasure(); return; }
    if (elapsed < 4700) return;

    const double lufs = proc.measuredLufs();
    const double peak = proc.getMeasuredPeakDb();
    proc.toggleMeasure();
    startedAt = juce::Time::getMillisecondCounterHiRes();

    if (lufs <= -50.0) { status = "Za cicho, graj dalej"; return; }

    auto& volKnob = paramKnobs[TonexMidi::ModelVol];
    const double error = proc.refLufs.load() - lufs;
    const int value = (int) volKnob.getValue();

    if (std::abs (error) <= 1.0)
    {
        matchDone = true;
        return stopMatch (peak > -0.5 ? "Gotowe (blisko przesteru!)" : "Gotowe");
    }
    if (++iteration >= 8)
    {
        matchDone = false;
        return stopMatch ("Nie trafiono, sprobuj ponownie");
    }

    if (previousValue >= 0 && std::abs (value - previousValue) >= 3)
    {
        const double measuredSlope = (lufs - previousLufs) / (value - previousValue);
        if (measuredSlope > 0.04)
            dbPerStep = juce::jlimit (0.08, 1.0, 0.5 * dbPerStep + 0.5 * measuredSlope);
    }
    previousValue = value; previousLufs = lufs;

    const int maxStep = (iteration == 1) ? 20 : 30;
    const int step = juce::jlimit (-maxStep, maxStep, juce::roundToInt (error / dbPerStep));
    const int next = juce::jlimit (0, 127, value + step);
    if (next == value) return stopMatch ("Brak zakresu MODEL.VOL");

    volKnob.setValue (next, juce::dontSendNotification);
    paramValueLabels[TonexMidi::ModelVol].setText (juce::String (next * 10.0 / 127.0, 1), juce::dontSendNotification);
    proc.paramValues[TonexMidi::ModelVol].store (next, std::memory_order_relaxed);
    sendVolume (next);
    status = peak > -0.5 ? "Koryguje (uwaga: peak!)..." : "Koryguje, graj dalej...";
}

void TonexVolCalibratorAudioProcessorEditor::drawThinMeter (juce::Graphics& g, juce::Rectangle<int> bounds,
                                                            double deltaLu, bool valid, const ThemePalette& pal)
{
    g.setColour (pal.lcdBg);
    g.fillRoundedRectangle (bounds.toFloat(), 6.0f);
    g.setColour (pal.panelBorder);
    g.drawRoundedRectangle (bounds.toFloat(), 6.0f, 1.0f);

    constexpr int numBars = 41;
    const float gap = 1.5f;
    const float innerX = bounds.getX() + 10.0f;
    const float innerW = bounds.getWidth() - 20.0f;
    const float barW = (innerW - gap * (numBars - 1)) / numBars;
    const float barY = bounds.getY() + 6.0f;
    const float barH = bounds.getHeight() - 12.0f;

    for (int i = 0; i < numBars; ++i)
    {
        const int val = i - 20;
        const int absV = std::abs (val);
        const float x = innerX + i * (barW + gap);

        bool active = false;
        if (valid)
        {
            const int rounded = juce::jlimit (-20, 20, juce::roundToInt (deltaLu));
            if (val == 0)      active = (rounded == 0);
            else if (val < 0)  active = (rounded <= val);
            else               active = (rounded >= val);
        }

        juce::Colour c = (absV <= 2) ? pal.lcdLitGreen
                       : (absV <= 7) ? pal.lcdLitAmber
                                     : pal.lcdLitRed;

        g.setColour (active ? c : pal.lcdUnlit);
        g.fillRoundedRectangle (x, barY, barW, barH, 1.2f);
    }

    g.setColour (pal.textSub);
    g.setFont (juce::FontOptions (10.0f));
    const int labelY = bounds.getBottom() + 2;
    for (const int tick : { -20, -15, -10, -5, 0, 5, 10, 15, 20 })
    {
        const int idx = tick + 20;
        const float cx = innerX + idx * (barW + gap) + barW * 0.5f;
        const juce::String txt = (tick > 0 ? "+" : "") + juce::String (tick);
        g.drawText (txt, (int) (cx - 16), labelY, 32, 16, juce::Justification::centred);
    }
}

void TonexVolCalibratorAudioProcessorEditor::drawStatusLedPill (juce::Graphics& g, juce::Rectangle<int> bounds,
                                                                const juce::String& label, juce::Colour colour,
                                                                bool active, const ThemePalette& pal)
{
    g.setColour (active ? colour.withAlpha (0.20f) : pal.buttonBg);
    g.fillRoundedRectangle (bounds.toFloat(), 6.0f);
    g.setColour (active ? colour : pal.panelBorder);
    g.drawRoundedRectangle (bounds.toFloat(), 6.0f, active ? 1.4f : 1.0f);

    const float cy = bounds.getCentreY();
    const float cx = bounds.getX() + 14.0f;
    g.setColour (active ? colour : colour.withMultipliedBrightness (0.25f).withAlpha (0.6f));
    g.fillEllipse (cx - 5.0f, cy - 5.0f, 10.0f, 10.0f);

    g.setColour (active ? pal.textMain : pal.textSub);
    g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
    g.drawText (label, bounds.withTrimmedLeft (26), juce::Justification::centredLeft);
}

void TonexVolCalibratorAudioProcessorEditor::paint (juce::Graphics& g)
{
    const auto pal = getPalette (static_cast<SkinTheme> (proc.skinTheme.load()));

    g.fillAll (pal.chassisBg);

    g.setColour (pal.headerBg);
    g.fillRect (0, 0, getWidth(), 44);
    g.setColour (juce::Colours::white.withAlpha (0.95f));
    g.setFont (juce::FontOptions (15.0f, juce::Font::bold));
    g.drawText ("TONEX VOL CALIBRATOR", 18, 0, 230, 44, juce::Justification::centredLeft);
    g.setColour (juce::Colours::grey);
    g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    g.drawText (juce::String ("v") + JucePlugin_VersionString, 218, 0, 70, 44, juce::Justification::centredLeft);

    auto leftPanel  = juce::Rectangle<int> (16, 58, 464, 486);
    g.setColour (pal.panelBg);
    g.fillRoundedRectangle (leftPanel.toFloat(), 10.0f);
    g.setColour (pal.panelBorder);
    g.drawRoundedRectangle (leftPanel.toFloat(), 10.0f, 1.2f);

    g.setColour (pal.textMain);
    g.setFont (juce::FontOptions (12.5f, juce::Font::bold));
    g.drawText ("CALIBRATION & MEASUREMENT", leftPanel.getX() + 18, leftPanel.getY() + 10, 300, 20, juce::Justification::centredLeft);

    if (drawerOpen)
    {
        auto rightPanel = juce::Rectangle<int> (496, 58, 468, 486);
        g.setColour (pal.panelBg);
        g.fillRoundedRectangle (rightPanel.toFloat(), 10.0f);
        g.setColour (pal.panelBorder);
        g.drawRoundedRectangle (rightPanel.toFloat(), 10.0f, 1.2f);

        g.setColour (pal.textMain);
        g.setFont (juce::FontOptions (12.5f, juce::Font::bold));
        g.drawText ("TONEX PARAMETERS (MANUAL CC)", rightPanel.getX() + 18, rightPanel.getY() + 10, 280, 20, juce::Justification::centredLeft);
        g.drawText ("EFFECTS / BLOCKS", rightPanel.getX() + 18, rightPanel.getY() + 318, 220, 20, juce::Justification::centredLeft);
    }

    // Czysty ekran LCD (bez wygaszonych "88")
    auto lcd = juce::Rectangle<int> (leftPanel.getX() + 16, leftPanel.getY() + 36, leftPanel.getWidth() - 32, 76);
    g.setColour (pal.lcdBg);
    g.fillRoundedRectangle (lcd.toFloat(), 8.0f);
    g.setColour (pal.panelBorder);
    g.drawRoundedRectangle (lcd.toFloat(), 8.0f, 1.2f);

    const double l = proc.measuredLufs(), r = proc.measuredRms();
    const double refL = proc.refLufs.load(), refR = proc.refRms.load();
    const double now = proc.computeRecentLufs();
    const double livePk = proc.getLivePeakDb();
    const bool valid = now > -70.0 && refL > -70.0;
    const double d = now - refL;

    g.setColour (! valid ? pal.lcdUnlit.brighter (0.25f)
                 : std::abs (d) <= 1.0 ? pal.lcdLitGreen
                 : std::abs (d) <= 3.0 ? pal.lcdLitAmber
                                       : pal.lcdLitRed);
    const juce::String deltaStr = valid ? ((d >= 0 ? "+" : "") + juce::String (d, 1) + " LU") : juce::String ("--.- LU");
    g.setFont (getLcdFont (40.0f));
    g.drawText (deltaStr, lcd.withTrimmedBottom (18), juce::Justification::centred);

    g.setColour (pal.lcdLitAmber.withAlpha (0.90f));
    g.setFont (juce::FontOptions (11.5f, juce::Font::bold));
    const juce::String presetStr = proc.getPresetLabel (currentPreset);
    g.drawText ("TARGET: " + fmt (refL) + " LUFS   |   " + presetStr,
                lcd.withTop (lcd.getBottom() - 22), juce::Justification::centred);

    auto meterRect = juce::Rectangle<int> (leftPanel.getX() + 16, lcd.getBottom() + 12, leftPanel.getWidth() - 32, 30);
    drawThinMeter (g, meterRect, d, valid, pal);

    const juce::String grajLabel = matching
        ? ("GRAJ (proba " + juce::String (iteration + 1) + "/8)")
        : "GRAJ";
    drawStatusLedPill (g, juce::Rectangle<int> (leftPanel.getX() + 16, meterRect.getBottom() + 26, 208, 30),
                       grajLabel, pal.lcdLitAmber, matching, pal);
    drawStatusLedPill (g, juce::Rectangle<int> (leftPanel.getRight() - 224, meterRect.getBottom() + 26, 208, 30),
                       "GOTOWE", pal.lcdLitGreen, matchDone && ! matching, pal);

    int ty = meterRect.getBottom() + 68;
    g.setFont (juce::FontOptions (12.8f));
    auto rowTxt = [&] (const juce::String& s, juce::Colour col)
    {
        g.setColour (col);
        g.drawText (s, leftPanel.getX() + 18, ty, leftPanel.getWidth() - 36, 20, juce::Justification::centredLeft);
        ty += 21;
    };
    rowTxt ("POMIAR:   " + fmt (l) + " LUFS   |   " + fmt (r) + " dBFS RMS   (" + juce::String (proc.measureSeconds(), 1) + " s)", pal.textMain);
    rowTxt ("WZORZEC:  " + fmt (refL) + " LUFS   |   " + fmt (refR) + " dBFS RMS", pal.textSub);
    rowTxt ("NA ZYWO:  " + fmt (proc.liveLufs.load()) + " LUFS   |   PEAK: " + fmt (livePk) + " dBFS",
            livePk > -0.5 ? pal.lcdLitRed : pal.textMain);
    rowTxt ("STATUS:   " + status, pal.accent);

    auto logBox = juce::Rectangle<int> (leftPanel.getX() + 16, leftPanel.getBottom() - 48, leftPanel.getWidth() - 32, 36);
    g.setColour (pal.logBg);
    g.fillRoundedRectangle (logBox.toFloat(), 6.0f);
    g.setColour (pal.panelBorder);
    g.drawRoundedRectangle (logBox.toFloat(), 6.0f, 1.0f);

    juce::String rxStr = "RX: brak";
    if (rxCount.load (std::memory_order_relaxed) > 0)
        rxStr = "RX: " + TonexMidi::describeMidiMessage (lastRxStatus.load(), lastRxD1.load(), lastRxD2.load());

    g.setColour (pal.logText);
    g.setFont (juce::FontOptions (11.2f, juce::Font::bold));
    g.drawText (rxStr, logBox.getX() + 8, logBox.getY() + 2, logBox.getWidth() - 16, 16, juce::Justification::centredLeft);
    g.setColour (pal.textSub);
    g.setFont (juce::FontOptions (10.8f));
    g.drawText ("TX: " + lastTxText, logBox.getX() + 8, logBox.getY() + 18, logBox.getWidth() - 16, 16, juce::Justification::centredLeft);
}

void TonexVolCalibratorAudioProcessorEditor::resized()
{
    skinSilverBtn.setBounds (getWidth() - 82,  8, 66, 28);
    skinBlackBtn.setBounds  (getWidth() - 154, 8, 66, 28);
    skinWhiteBtn.setBounds  (getWidth() - 226, 8, 66, 28);

    auto leftX = 32;
    auto leftW = 432;
    midiBox.setBounds       (leftX, 342, leftW - 108, 28);
    channelBox.setBounds    (leftX + leftW - 100, 342, 100, 28);
    inputBox.setBounds      (leftX, 376, leftW - 76, 28);
    renamePresetBtn.setBounds (leftX + leftW - 68, 376, 68, 28);

    measureButton.setBounds (leftX, 412, (leftW - 10) / 2, 34);
    refButton.setBounds     (leftX + (leftW - 10) / 2 + 10, 412, (leftW - 10) / 2, 34);
    matchButton.setBounds   (leftX, 450, leftW, 38);

    const int rx = 512;
    const int rw = 436;
    syncButton.setBounds (rx + rw - 74, 68, 74, 24);

    const int colW = rw / 4;
    const int rowH = 128;
    const int startY = 104;

    for (int i = 0; i < TonexMidi::NumParams; ++i)
    {
        const int col = i % 4;
        const int row = i / 4;
        const int x = rx + col * colW;
        const int y = startY + row * rowH;

        paramLabels[(size_t) i].setBounds      (x, y, colW, 18);
        paramKnobs[(size_t) i].setBounds       (x + (colW - 86) / 2, y + 18, 86, 86);
        paramValueLabels[(size_t) i].setBounds (x, y + 104, colW, 18);
    }

    const int fxY = 408;
    const int fxGap = 10;
    const int fxW = (rw - fxGap * 2) / 3;
    const int fxH = 38;
    const int gearW = 28;

    for (int i = 0; i < TonexMidi::NumBlocks; ++i)
    {
        const int r = i / 3;
        const int c = i % 3;
        const int bx = rx + c * (fxW + fxGap);
        const int by = fxY + r * (fxH + 10);
        blockButtons[(size_t) i].setBounds     (bx, by, fxW - gearW - 4, fxH);
        blockGearButtons[(size_t) i].setBounds (bx + fxW - gearW, by, gearW, fxH);
    }

    resetChainButton.setBounds (rx + 2 * (fxW + fxGap), fxY + (fxH + 10), fxW, fxH);

    drawerButton.setBounds (leftX, 496, leftW, 30);

    syncButton.setVisible (drawerOpen);
    resetChainButton.setVisible (drawerOpen);
    for (int i = 0; i < TonexMidi::NumParams; ++i)
    {
        paramKnobs[(size_t) i].setVisible (drawerOpen);
        paramLabels[(size_t) i].setVisible (drawerOpen);
        paramValueLabels[(size_t) i].setVisible (drawerOpen);
    }
    for (int i = 0; i < TonexMidi::NumBlocks; ++i)
    {
        blockButtons[(size_t) i].setVisible (drawerOpen);
        blockGearButtons[(size_t) i].setVisible (drawerOpen);
    }
}
