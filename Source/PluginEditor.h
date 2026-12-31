#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"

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

    TonexVolCalibratorAudioProcessor& proc;
    void sendVolume (int value);
    void startMatch();
    void stopMatch (const juce::String& message);
    void matchStep();

    juce::ComboBox midiBox, channelBox;
    juce::Label volumeLabel;
    juce::Slider volume;
    juce::TextButton matchButton { "DOPASUJ" };
    juce::Array<juce::MidiDeviceInfo> devices;
    std::unique_ptr<juce::MidiOutput> midi;
    juce::String status { "Wybierz wyjscie MIDI" };

    bool matching = false;
    bool matchDone = false;
    bool volumeKnown = false;
    double startedAt = 0, previousLufs = 0, dbPerStep = 0.3;
    int previousValue = -1, iteration = 0;
    int currentPreset = -1;

    juce::ComboBox inputBox;
    juce::Array<juce::MidiDeviceInfo> inputs;
    std::atomic<int> receivedPreset { -1 };
    std::atomic<int> receivedVolume { -1 };
    std::atomic<int> lastRx { 0 }, rxCount { 0 };
    std::unique_ptr<juce::MidiInput> midiIn; // ostatnie pole: zamykane jako pierwsze
    juce::TextButton measureButton { "START" }, refButton { "Zapisz jako wzorzec" };
};
