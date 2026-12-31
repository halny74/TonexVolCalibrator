#include "PluginEditor.h"

static juce::String fmt (double v) { return v <= -70.0 ? juce::String ("--.-") : juce::String (v, 1); }

TonexVolCalibratorAudioProcessorEditor::TonexVolCalibratorAudioProcessorEditor (TonexVolCalibratorAudioProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    addAndMakeVisible (measureButton);
    addAndMakeVisible (refButton);
    measureButton.onClick = [this] { stopMatch ({}); proc.toggleMeasure(); };
    refButton.onClick = [this]
    {
        if (matching || proc.isMeasuring()) return;
        const double l = proc.measuredLufs();
        if (l > -70.0) { proc.refLufs = (float) l; proc.refRms = (float) proc.measuredRms(); }
    };
    devices = juce::MidiOutput::getAvailableDevices();
    for (int i = 0; i < devices.size(); ++i) midiBox.addItem (devices[i].name, i + 1);
    midiBox.setTextWhenNothingSelected ("Wyjscie MIDI (Tonex)");
    midiBox.onChange = [this]
    {
        stopMatch ({});
        midi = juce::MidiOutput::openDevice (devices[midiBox.getSelectedId() - 1].identifier);
        status = midi != nullptr ? "MIDI polaczone" : "Nie mozna otworzyc MIDI";
    };
    for (int i = 1; i <= 16; ++i) channelBox.addItem ("Kanal " + juce::String (i), i);
    channelBox.setSelectedId (1);
    inputs = juce::MidiInput::getAvailableDevices();
    for (int i = 0; i < inputs.size(); ++i) inputBox.addItem (inputs[i].name, i + 1);
    inputBox.setTextWhenNothingSelected ("Wejscie MIDI (z Toneksa)");
    inputBox.onChange = [this]
    {
        midiIn = juce::MidiInput::openDevice (inputs[inputBox.getSelectedId() - 1].identifier, this);
        if (midiIn != nullptr) midiIn->start();
        status = midiIn != nullptr ? "Nasluchuje Toneksa" : "Nie mozna otworzyc wejscia MIDI";
    };
    addAndMakeVisible (inputBox);
    volume.setRange (0, 127, 1);
    volume.textFromValueFunction = [] (double v) { return juce::String (v * 10.0 / 127.0, 1); };
    volume.valueFromTextFunction = [] (const juce::String& t) { return t.replaceCharacter (',', '.').getDoubleValue() * 12.7; };
    volume.updateText();
    volume.setValue (64, juce::dontSendNotification);
    volume.onValueChange = [this] { volumeKnown = true; stopMatch ("Recznie"); sendVolume ((int) volume.getValue()); };
    matchButton.onClick = [this] { matching ? stopMatch ("Przerwano") : startMatch(); };
    for (juce::Component* comp : { (juce::Component*) &midiBox, (juce::Component*) &channelBox,
                                   (juce::Component*) &volume, (juce::Component*) &matchButton })
        addAndMakeVisible (comp);
    setSize (420, 480);
    startTimerHz (15);
}

// watek MIDI: tylko ustawia flagi, reszta w timerCallback
void TonexVolCalibratorAudioProcessorEditor::handleIncomingMidiMessage (juce::MidiInput*, const juce::MidiMessage& m)
{
    const auto* d = m.getRawData();
    if (d[0] == 0xF8 || d[0] == 0xFE) return; // zegar i active sensing
    lastRx = (d[0] << 16) | (m.getRawDataSize() > 1 ? d[1] << 8 : 0) | (m.getRawDataSize() > 2 ? d[2] : 0);
    ++rxCount;

    if (m.isProgramChange()) presetChanged = true;
    else if (m.isControllerOfType (103)) receivedVolume = m.getControllerValue();
}

void TonexVolCalibratorAudioProcessorEditor::timerCallback()
{
    if (presetChanged.exchange (false))
    {
        stopMatch ({});
        proc.restartMeasure();
        volumeKnown = false;
        status = "Nowy preset, mierze";
    }
    const int incoming = receivedVolume.exchange (-1);
    if (incoming >= 0 && ! matching)
    {
        volume.setValue (incoming, juce::dontSendNotification);
        volumeKnown = true;
    }

    measureButton.setButtonText (proc.isMeasuring() ? "STOP" : "START");
    if (matching) matchStep();
    matchButton.setButtonText (matching ? "PRZERWIJ" : "DOPASUJ");
    repaint();
}

void TonexVolCalibratorAudioProcessorEditor::sendVolume (int value)
{
    if (midi != nullptr)
        midi->sendMessageNow (juce::MidiMessage::controllerEvent (channelBox.getSelectedId(), 103, value));
}

void TonexVolCalibratorAudioProcessorEditor::startMatch()
{
    if (midi == nullptr)              { status = "Najpierw wybierz MIDI"; return; }
    if (proc.refLufs.load() <= -70.f) { status = "Najpierw zapisz wzorzec"; return; }
    if (proc.isMeasuring()) proc.toggleMeasure();
    matching = true; iteration = 0; previousValue = -1; dbPerStep = 0.3;
    if (! volumeKnown) volume.setValue (64, juce::dontSendNotification); // nieznana: start od 5.0
    volumeKnown = true;
    sendVolume ((int) volume.getValue());
    startedAt = juce::Time::getMillisecondCounterHiRes();
    status = "Graj rowno...";
}

void TonexVolCalibratorAudioProcessorEditor::stopMatch (const juce::String& message)
{
    if (matching && proc.isMeasuring()) proc.toggleMeasure();
    matching = false;
    if (message.isNotEmpty()) status = message;
}

// 0.7 s na ustabilizowanie, potem 4 s pomiaru i korekta
void TonexVolCalibratorAudioProcessorEditor::matchStep()
{
    const double elapsed = juce::Time::getMillisecondCounterHiRes() - startedAt;
    if (elapsed < 700) return;
    if (! proc.isMeasuring()) { proc.toggleMeasure(); return; }
    if (elapsed < 4700) return;

    const double lufs = proc.measuredLufs();
    proc.toggleMeasure();
    startedAt = juce::Time::getMillisecondCounterHiRes();
    if (lufs <= -50.0) { status = "Za cicho, graj dalej"; return; }

    const double error = proc.refLufs.load() - lufs;
    const int value = (int) volume.getValue();
    if (std::abs (error) <= 1.0) return stopMatch ("Gotowe");
    if (++iteration >= 8)        return stopMatch ("Nie trafiono, sprobuj ponownie");

    // ile dB daje jeden krok CC: liczone z poprzedniej proby
    if (previousValue >= 0 && value != previousValue)
        dbPerStep = juce::jlimit (0.08, 1.0, (lufs - previousLufs) / (value - previousValue));
    previousValue = value; previousLufs = lufs;

    const int step = juce::jlimit (-30, 30, juce::roundToInt (error / dbPerStep));
    const int next = juce::jlimit (0, 127, value + step);
    if (next == value) return stopMatch ("Brak zakresu MODEL.VOL");

    volume.setValue (next, juce::dontSendNotification);
    sendVolume (next);
    status = "Koryguje, graj dalej...";
}

void TonexVolCalibratorAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff1a1d24));
    const double l = proc.measuredLufs(), r = proc.measuredRms();
    const double refL = proc.refLufs.load(), refR = proc.refRms.load();
    const double now = proc.recentLufs.load();
    const bool valid = now > -70.0 && refL > -70.0;
    const double d = now - refL;

    g.setColour (! valid ? juce::Colours::grey
                 : std::abs (d) <= 1.0 ? juce::Colours::limegreen
                 : std::abs (d) <= 3.0 ? juce::Colours::orange : juce::Colours::red);
    g.setFont (juce::FontOptions (46.0f));
    g.drawText (valid ? (d >= 0 ? "+" : "") + juce::String (d, 1) + " LU" : juce::String ("--.- LU"),
                0, 10, getWidth(), 60, juce::Justification::centred);

    g.setColour (juce::Colours::grey);
    g.setFont (juce::FontOptions (12.0f));
    {
        const int rx = lastRx.load(), st = rx >> 16, d1 = (rx >> 8) & 127, d2 = rx & 127;
        juce::String text = "Odebrano z MIDI: nic";
        if (rxCount.load() > 0)
        {
            if ((st & 0xF0) == 0xB0)      text = "CC " + juce::String (d1) + " = " + juce::String (d2);
            else if ((st & 0xF0) == 0xC0) text = "PC " + juce::String (d1);
            else                          text = "inny, status " + juce::String (st);
            if (st < 0xF0) text << ", kanal " << ((st & 15) + 1);
            text = "Odebrano z MIDI: " + text + "  (nr " + juce::String (rxCount.load()) + ")";
        }
        g.setColour (juce::Colours::skyblue);
        g.setFont (juce::FontOptions (13.0f));
        g.drawText (text, 8, getHeight() - 18, getWidth() - 16, 16, juce::Justification::centred);
    }
    g.setColour (juce::Colours::grey);
    g.setFont (juce::FontOptions (12.0f));
    g.drawText ("v1.5.0", getWidth() - 60, 4, 54, 16, juce::Justification::centredRight);

    if (matching)
    {
        const double ms = juce::Time::getMillisecondCounterHiRes() - startedAt;
        const int left = juce::jmax (0, (int) std::ceil ((4700.0 - ms) / 1000.0));
        g.setColour (juce::Colours::yellow);
        g.setFont (juce::FontOptions (18.0f));
        g.drawText ("GRAJ!  proba " + juce::String (iteration + 1) + " z maks. 8, jeszcze " + juce::String (left) + " s",
                    0, 62, getWidth(), 22, juce::Justification::centred);
    }

    g.setColour (juce::Colours::white);
    g.setFont (juce::FontOptions (15.0f));
    auto line = [&] (const juce::String& s, int y) { g.drawText (s, 0, y, getWidth(), 24, juce::Justification::centred); };
    line ("Pomiar:   " + fmt (l) + " LUFS   |   " + fmt (r) + " dBFS RMS", 85);
    line ("Wzorzec:   " + fmt (refL) + " LUFS   |   " + fmt (refR) + " dBFS RMS", 112);
    line ("Roznica RMS: " + (r > -70.0 && refR > -70.0 ? juce::String (r - refR, 1) + " dB" : juce::String ("--.-")), 139);
    line ("Czas pomiaru: " + juce::String (proc.measureSeconds(), 1) + " s" + (proc.isMeasuring() ? "" : " (stop)"), 232);
    line (status + "   |   MODEL.VOL " + juce::String (volume.getValue() * 10.0 / 127.0, 1), 205);
    line ("Na zywo:   " + fmt (proc.liveLufs.load()) + " LUFS   |   " + fmt (proc.liveRms.load()) + " dBFS RMS", 175);
}

void TonexVolCalibratorAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced (20);
    auto row = area.removeFromBottom (40);
    area.removeFromBottom (8);
    matchButton.setBounds (area.removeFromBottom (44));
    area.removeFromBottom (8);
    volume.setBounds (area.removeFromBottom (30));
    area.removeFromBottom (8);
    inputBox.setBounds (area.removeFromBottom (28));
    area.removeFromBottom (8);
    auto midiRow = area.removeFromBottom (28);
    channelBox.setBounds (midiRow.removeFromRight (100));
    midiBox.setBounds (midiRow.withTrimmedRight (8));
    measureButton.setBounds (row.removeFromLeft (row.getWidth() / 2 - 6));
    row.removeFromLeft (12);
    refButton.setBounds (row);
}
