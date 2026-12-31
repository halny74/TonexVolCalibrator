#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "Theme.h"
#include "TonexMidiMap.h"

class TonexKnobLookAndFeel : public juce::LookAndFeel_V4
{
public:
    ThemePalette palette = getPalette (SkinTheme::White);

    void drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                           float sliderPos, float rotaryStartAngle, float rotaryEndAngle,
                           juce::Slider&) override
    {
        const float radius = juce::jmin (width, height) * 0.40f;
        const float cx = x + width * 0.5f;
        const float cy = y + height * 0.5f;

        // Kreski podzialki dookola galki (jak w TONEX Pedal)
        const int numTicks = 11;
        g.setColour (palette.textSub.withAlpha (0.75f));
        for (int i = 0; i < numTicks; ++i)
        {
            const float norm = i / float (numTicks - 1);
            const float ang = rotaryStartAngle + norm * (rotaryEndAngle - rotaryStartAngle);
            const float r1 = radius + 4.0f;
            const float r2 = radius + (i == 0 || i == 5 || i == 10 ? 9.5f : 7.0f);
            g.drawLine (cx + r1 * std::sin (ang), cy - r1 * std::cos (ang),
                        cx + r2 * std::sin (ang), cy - r2 * std::cos (ang),
                        (i == 0 || i == 5 || i == 10) ? 1.8f : 1.1f);
        }

        // Cien + korpus galki
        g.setColour (juce::Colours::black.withAlpha (0.18f));
        g.fillEllipse (cx - radius + 1.5f, cy - radius + 2.5f, radius * 2.0f, radius * 2.0f);

        g.setColour (palette.knobRing);
        g.fillEllipse (cx - radius, cy - radius, radius * 2.0f, radius * 2.0f);

        const float innerR = radius - 3.0f;
        juce::ColourGradient grad (palette.knobBody.brighter (0.12f), cx - innerR * 0.5f, cy - innerR * 0.5f,
                                   palette.knobBody.darker (0.14f), cx + innerR * 0.6f, cy + innerR * 0.6f, false);
        g.setGradientFill (grad);
        g.fillEllipse (cx - innerR, cy - innerR, innerR * 2.0f, innerR * 2.0f);

        // Wskaznik pozycji
        const float angle = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);
        g.setColour (palette.knobTick);
        g.drawLine (cx + innerR * 0.25f * std::sin (angle), cy - innerR * 0.25f * std::cos (angle),
                    cx + innerR * 0.88f * std::sin (angle), cy - innerR * 0.88f * std::cos (angle), 2.6f);
    }
};

class TonexVolCalibratorAudioProcessorEditor : public juce::AudioProcessorEditor,
                                               private juce::Timer,
                                               private juce::MidiInputCallback
{
public:
    explicit TonexVolCalibratorAudioProcessorEditor (TonexVolCalibratorAudioProcessor&);
    ~TonexVolCalibratorAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void handleIncomingMidiMessage (juce::MidiInput*, const juce::MidiMessage&) override;

    void applyTheme (SkinTheme newTheme);
    void sendCc (int cc, int value);
    void sendVolume (int value);
    void startMatch();
    void stopMatch (const juce::String& message);
    void matchStep();
    void drawThinMeter (juce::Graphics& g, juce::Rectangle<int> bounds, double deltaLu, bool valid, const ThemePalette& pal);
    void drawStatusLedPill (juce::Graphics& g, juce::Rectangle<int> bounds, const juce::String& label,
                            juce::Colour colour, bool active, const ThemePalette& pal);

    TonexVolCalibratorAudioProcessor& proc;
    TonexKnobLookAndFeel knobLnf;

    // Przelaczniki skorki
    juce::TextButton skinWhiteBtn { "WHITE" };
    juce::TextButton skinBlackBtn { "BLACK" };
    juce::TextButton skinSilverBtn { "SILVER" };

    // Lewy panel: MIDI & Kalibracja
    juce::ComboBox midiBox, channelBox, inputBox;
    juce::TextButton measureButton { "START / STOP" };
    juce::TextButton refButton { "ZAPISZ WZORZEC" };
    juce::TextButton matchButton { "DOPASUJ MODEL.VOL" };

    // Prawy panel: Galki i bloki TONEX
    std::array<juce::Slider, TonexMidi::NumParams> paramKnobs;
    std::array<juce::Label, TonexMidi::NumParams> paramLabels;
    std::array<juce::Label, TonexMidi::NumParams> paramValueLabels;
    std::array<juce::TextButton, TonexMidi::NumBlocks> blockButtons;
    juce::TextButton syncButton { "SYNC" };
    juce::TextButton resetChainButton { "RESET CHAIN" };

    juce::Array<juce::MidiDeviceInfo> devices;
    juce::Array<juce::MidiDeviceInfo> inputs;
    std::unique_ptr<juce::MidiOutput> midi;

    juce::String status { "Wybierz wyjscie MIDI" };
    juce::String lastTxText { "--" };

    bool matching = false;
    bool matchDone = false;
    bool volumeKnown = false;
    double startedAt = 0, previousLufs = 0, dbPerStep = 0.3;
    int previousValue = -1, iteration = 0;
    int currentPreset = -1;

    std::atomic<int> receivedPreset { -1 };
    std::atomic<int> receivedCcNum { -1 };
    std::atomic<int> receivedCcVal { -1 };
    std::atomic<int> lastRxStatus { 0 }, lastRxD1 { 0 }, lastRxD2 { 0 }, rxCount { 0 };
    std::unique_ptr<juce::MidiInput> midiIn; // ostatnie pole: zamykane jako pierwsze
};
