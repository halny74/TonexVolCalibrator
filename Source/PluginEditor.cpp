#include "PluginEditor.h"
#include <cmath>

static juce::String fmt (double v) { return v <= -70.0 ? juce::String ("--.-") : juce::String (v, 1); }

static void drawLed (juce::Graphics& g, float cx, float cy, float radius, juce::Colour colour, bool active)
{
    if (active)
    {
        g.setColour (colour.withAlpha (0.28f));
        g.fillEllipse (cx - radius - 3.0f, cy - radius - 3.0f, (radius + 3.0f) * 2.0f, (radius + 3.0f) * 2.0f);
        g.setColour (colour);
    }
    else
    {
        g.setColour (colour.withMultipliedBrightness (0.28f).withAlpha (0.65f));
    }
    g.fillEllipse (cx - radius, cy - radius, radius * 2.0f, radius * 2.0f);

    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.drawEllipse (cx - radius, cy - radius, radius * 2.0f, radius * 2.0f, 1.0f);

    if (active)
    {
        g.setColour (juce::Colours::white.withAlpha (0.55f));
        g.fillEllipse (cx - radius * 0.45f, cy - radius * 0.55f, radius * 0.55f, radius * 0.4f);
    }
}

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
        if (l > -70.0)
        {
            proc.refLufs.store ((float) l);
            proc.refRms.store ((float) proc.measuredRms());
            status = "Zapisano wzorzec";
        }
    };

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
        const int ch = juce::jlimit (1, 16, channelBox.getSelectedId());
        proc.midiChannel.store (ch);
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
    addAndMakeVisible (inputBox);

    volumeLabel.setText ("MODEL.VOL:", juce::dontSendNotification);
    volumeLabel.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    volumeLabel.setColour (juce::Label::textColourId, juce::Colours::lightgrey);
    volumeLabel.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (volumeLabel);

    volume.setRange (0, 127, 1);
    volume.textFromValueFunction = [] (double v) { return juce::String (v * 10.0 / 127.0, 1); };
    volume.valueFromTextFunction = [] (const juce::String& t) { return t.replaceCharacter (',', '.').getDoubleValue() * 12.7; };
    volume.updateText();
    volume.setValue (64, juce::dontSendNotification);
    volume.onValueChange = [this]
    {
        const int v = (int) volume.getValue();
        volumeKnown = true;
        matchDone = false;
        stopMatch ("Recznie");
        sendVolume (v);
        if (currentPreset >= 0) proc.setSavedPresetVolume (currentPreset, v);
    };

    matchButton.onClick = [this] { matching ? stopMatch ("Przerwano") : startMatch(); };

    for (juce::Component* comp : { (juce::Component*) &midiBox, (juce::Component*) &channelBox,
                                   (juce::Component*) &volume, (juce::Component*) &matchButton })
        addAndMakeVisible (comp);

    setSize (440, 540);
    startTimerHz (15);
}

TonexVolCalibratorAudioProcessorEditor::~TonexVolCalibratorAudioProcessorEditor()
{
    stopTimer();
    if (midiIn != nullptr) { midiIn->stop(); midiIn.reset(); }
    midi.reset();
}

// watek MIDI: tylko ustawia atomy, reszta w timerCallback
void TonexVolCalibratorAudioProcessorEditor::handleIncomingMidiMessage (juce::MidiInput*, const juce::MidiMessage& m)
{
    const auto* d = m.getRawData();
    if (d[0] == 0xF8 || d[0] == 0xFE) return; // zegar i active sensing
    lastRx.store ((d[0] << 16) | (m.getRawDataSize() > 1 ? d[1] << 8 : 0) | (m.getRawDataSize() > 2 ? d[2] : 0),
                  std::memory_order_relaxed);
    rxCount.fetch_add (1, std::memory_order_relaxed);

    if (m.isProgramChange())
        receivedPreset.store (m.getProgramChangeNumber(), std::memory_order_relaxed);
    else if (m.isControllerOfType (103))
        receivedVolume.store (m.getControllerValue(), std::memory_order_relaxed);
}

void TonexVolCalibratorAudioProcessorEditor::timerCallback()
{
    const int pc = receivedPreset.exchange (-1, std::memory_order_relaxed);
    if (pc >= 0)
    {
        stopMatch ({});
        matchDone = false;
        currentPreset = pc;
        proc.restartMeasure();
        const int saved = proc.getSavedPresetVolume (pc);
        if (saved >= 0)
        {
            volume.setValue (saved, juce::dontSendNotification);
            volumeKnown = true;
            status = "Preset PC " + juce::String (pc) + " (pamiec: " + juce::String (saved * 10.0 / 127.0, 1) + ")";
        }
        else
        {
            volumeKnown = false;
            status = "Preset PC " + juce::String (pc) + ", mierze";
        }
    }

    const int incoming = receivedVolume.exchange (-1, std::memory_order_relaxed);
    if (incoming >= 0 && ! matching)
    {
        volume.setValue (incoming, juce::dontSendNotification);
        volumeKnown = true;
        if (currentPreset >= 0) proc.setSavedPresetVolume (currentPreset, incoming);
    }

    measureButton.setButtonText (proc.isMeasuring() ? "STOP" : "START");
    if (matching) matchStep();
    matchButton.setButtonText (matching ? "PRZERWIJ" : "DOPASUJ");
    repaint();
}

void TonexVolCalibratorAudioProcessorEditor::sendVolume (int value)
{
    if (midi != nullptr)
        midi->sendMessageNow (juce::MidiMessage::controllerEvent (proc.midiChannel.load(), 103, value));
}

void TonexVolCalibratorAudioProcessorEditor::startMatch()
{
    if (midi == nullptr)              { status = "Najpierw wybierz MIDI"; return; }
    if (proc.refLufs.load() <= -70.f) { status = "Najpierw zapisz wzorzec"; return; }
    if (proc.isMeasuring()) proc.toggleMeasure();
    matching = true; matchDone = false; iteration = 0; previousValue = -1; dbPerStep = 0.3;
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
    const double peak = proc.getMeasuredPeakDb();
    proc.toggleMeasure();
    startedAt = juce::Time::getMillisecondCounterHiRes();

    if (lufs <= -50.0) { status = "Za cicho, graj dalej"; return; }

    const double error = proc.refLufs.load() - lufs;
    const int value = (int) volume.getValue();

    if (std::abs (error) <= 1.0)
    {
        matchDone = true;
        if (currentPreset >= 0) proc.setSavedPresetVolume (currentPreset, value);
        return stopMatch (peak > -0.5 ? "Gotowe (uwaga: blisko przesteru!)" : "Gotowe");
    }
    if (++iteration >= 8)
    {
        matchDone = false;
        return stopMatch ("Nie trafiono, sprobuj ponownie");
    }

    // Bezpieczna aktualizacja nachylenia (tylko gdy zmiana ma ten sam znak co zmiana CC)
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

    volume.setValue (next, juce::dontSendNotification);
    sendVolume (next);
    if (currentPreset >= 0) proc.setSavedPresetVolume (currentPreset, next);
    status = peak > -0.5 ? "Koryguje (uwaga: peak!)..." : "Koryguje, graj dalej...";
}

void TonexVolCalibratorAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff1a1d24));

    // Naglowek z numerem wersji
    g.setColour (juce::Colour (0xff232833));
    g.fillRect (0, 0, getWidth(), 28);
    g.setColour (juce::Colours::white.withAlpha (0.9f));
    g.setFont (juce::FontOptions (13.5f, juce::Font::bold));
    g.drawText ("Tonex Vol Calibrator  v1.6.1G", 12, 0, getWidth() - 24, 28, juce::Justification::centredLeft);

    const double l = proc.measuredLufs(), r = proc.measuredRms();
    const double refL = proc.refLufs.load(), refR = proc.refRms.load();
    const double now = proc.computeRecentLufs();
    const double livePk = proc.getLivePeakDb();
    const bool valid = now > -70.0 && refL > -70.0;
    const double d = now - refL;

    // Duzy wskaznik roznicy LU
    g.setColour (! valid ? juce::Colours::grey
                 : std::abs (d) <= 1.0 ? juce::Colours::limegreen
                 : std::abs (d) <= 3.0 ? juce::Colours::orange : juce::Colours::red);
    g.setFont (juce::FontOptions (44.0f, juce::Font::bold));
    g.drawText (valid ? (d >= 0 ? "+" : "") + juce::String (d, 1) + " LU" : juce::String ("--.- LU"),
                0, 32, getWidth(), 48, juce::Justification::centred);

    // Pasek diod LED dla LUFS w zakresie -10..+10 (21 diod, co 1 LU)
    {
        constexpr int numLeds = 21;
        const float ledSpacing = 17.5f;
        const float totalWidth = (numLeds - 1) * ledSpacing;
        const float startX = (getWidth() - totalWidth) * 0.5f;
        const float ledY = 92.0f;
        const float ledRadius = 5.0f;

        for (int i = 0; i < numLeds; ++i)
        {
            const int dbVal = i - 10; // -10 .. +10
            const float cx = startX + i * ledSpacing;
            const int absDb = std::abs (dbVal);

            juce::Colour c = (absDb <= 1) ? juce::Colours::limegreen
                           : (absDb <= 3) ? juce::Colours::orange
                                          : juce::Colours::red;

            bool active = false;
            if (valid)
            {
                const int rounded = juce::jlimit (-10, 10, juce::roundToInt (d));
                if (dbVal == 0)
                    active = (rounded == 0);
                else if (dbVal < 0)
                    active = (rounded <= dbVal);
                else
                    active = (rounded >= dbVal);
            }

            drawLed (g, cx, ledY, ledRadius, c, active);
        }

        // Etykiety skali pod diodami
        g.setColour (juce::Colours::grey);
        g.setFont (juce::FontOptions (10.5f));
        g.drawText ("-10", (int) (startX - 14), (int) (ledY + 8), 28, 14, juce::Justification::centred);
        g.drawText ("-5",  (int) (startX + 5 * ledSpacing - 14), (int) (ledY + 8), 28, 14, juce::Justification::centred);
        g.drawText ("0",   (int) (startX + 10 * ledSpacing - 14), (int) (ledY + 8), 28, 14, juce::Justification::centred);
        g.drawText ("+5",  (int) (startX + 15 * ledSpacing - 14), (int) (ledY + 8), 28, 14, juce::Justification::centred);
        g.drawText ("+10", (int) (startX + 20 * ledSpacing - 14), (int) (ledY + 8), 28, 14, juce::Justification::centred);
    }

    // Diody stanu pomiaru: GRAC / GOTOWE
    {
        const float y = 126.0f;
        const float rLed = 6.0f;
        const float leftX = getWidth() * 0.5f - 78.0f;
        const float rightX = getWidth() * 0.5f + 22.0f;

        drawLed (g, leftX, y, rLed, juce::Colours::yellow, matching);
        g.setColour (matching ? juce::Colours::yellow : juce::Colours::grey);
        g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
        g.drawText ("GRAC", (int) (leftX + 11), (int) (y - 9), 52, 18, juce::Justification::centredLeft);

        drawLed (g, rightX, y, rLed, juce::Colours::limegreen, matchDone && ! matching);
        g.setColour (matchDone && ! matching ? juce::Colours::limegreen : juce::Colours::grey);
        g.drawText ("GOTOWE", (int) (rightX + 11), (int) (y - 9), 70, 18, juce::Justification::centredLeft);
    }

    if (matching)
    {
        const double ms = juce::Time::getMillisecondCounterHiRes() - startedAt;
        const int left = juce::jmax (0, (int) std::ceil ((4700.0 - ms) / 1000.0));
        g.setColour (juce::Colours::yellow);
        g.setFont (juce::FontOptions (14.5f, juce::Font::bold));
        g.drawText ("Proba " + juce::String (iteration + 1) + " z maks. 8, jeszcze " + juce::String (left) + " s",
                    0, 142, getWidth(), 20, juce::Justification::centred);
    }

    g.setColour (juce::Colours::white);
    g.setFont (juce::FontOptions (14.0f));
    auto line = [&] (const juce::String& s, int y) { g.drawText (s, 0, y, getWidth(), 22, juce::Justification::centred); };
    line ("Pomiar:   " + fmt (l) + " LUFS   |   " + fmt (r) + " dBFS RMS", 168);
    line ("Wzorzec:   " + fmt (refL) + " LUFS   |   " + fmt (refR) + " dBFS RMS", 191);
    line ("Roznica RMS: " + (r > -70.0 && refR > -70.0 ? juce::String (r - refR, 1) + " dB" : juce::String ("--.-")), 214);
    line ("Na zywo:   " + fmt (proc.liveLufs.load()) + " LUFS   |   " + fmt (proc.liveRms.load()) + " dBFS", 241);

    g.setColour (livePk > -0.5 ? juce::Colours::red : (livePk > -3.0 ? juce::Colours::orange : juce::Colours::lightgrey));
    line ("Peak: " + fmt (livePk) + " dBFS" + (currentPreset >= 0 ? "   |   PC: " + juce::String (currentPreset) : ""), 264);

    g.setColour (juce::Colours::white);
    line (status + "   |   MODEL.VOL " + juce::String (volume.getValue() * 10.0 / 127.0, 1), 290);
    line ("Czas pomiaru: " + juce::String (proc.measureSeconds(), 1) + " s" + (proc.isMeasuring() ? "" : " (stop)"), 313);

    {
        const int rx = lastRx.load (std::memory_order_relaxed);
        const int st = rx >> 16, d1 = (rx >> 8) & 127, d2 = rx & 127;
        juce::String text = "Odebrano z MIDI: nic";
        if (rxCount.load (std::memory_order_relaxed) > 0)
        {
            if ((st & 0xF0) == 0xB0)      text = "CC " + juce::String (d1) + " = " + juce::String (d2);
            else if ((st & 0xF0) == 0xC0) text = "PC " + juce::String (d1);
            else                          text = "inny, status " + juce::String (st);
            if (st < 0xF0) text << ", kanal " << ((st & 15) + 1);
            text = "Odebrano z MIDI: " + text + "  (nr " + juce::String (rxCount.load (std::memory_order_relaxed)) + ")";
        }
        g.setColour (juce::Colours::skyblue);
        g.setFont (juce::FontOptions (12.0f));
        g.drawText (text, 8, getHeight() - 18, getWidth() - 16, 16, juce::Justification::centred);
    }
}

void TonexVolCalibratorAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced (20);
    area.removeFromBottom (10);
    auto row = area.removeFromBottom (38);
    area.removeFromBottom (8);
    matchButton.setBounds (area.removeFromBottom (42));
    area.removeFromBottom (8);

    auto volRow = area.removeFromBottom (28);
    volumeLabel.setBounds (volRow.removeFromLeft (90));
    volume.setBounds (volRow);

    area.removeFromBottom (8);
    inputBox.setBounds (area.removeFromBottom (26));
    area.removeFromBottom (8);
    auto midiRow = area.removeFromBottom (26);
    channelBox.setBounds (midiRow.removeFromRight (100));
    midiBox.setBounds (midiRow.withTrimmedRight (8));
    measureButton.setBounds (row.removeFromLeft (row.getWidth() / 2 - 6));
    row.removeFromLeft (12);
    refButton.setBounds (row);
}
