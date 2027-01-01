#pragma once
#include <JuceHeader.h>
#include <array>
#include <atomic>
#include "Loudness.h"
#include "TonexMidiMap.h"
#include "Theme.h"

class TonexVolCalibratorAudioProcessor : public juce::AudioProcessor
{
public:
    static constexpr int maxBlocks = 3000;

    TonexVolCalibratorAudioProcessor();

    void prepareToPlay (double sampleRate, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    void toggleMeasure();
    void restartMeasure();
    double measureSeconds() const { return count.load (std::memory_order_acquire) * 0.1; }
    bool isMeasuring() const { return measuring.load (std::memory_order_relaxed); }

    double measuredLufs() const;
    double measuredRms() const;
    double computeRecentLufs() const;
    double getMeasuredPeakDb() const { return measuredPeakDb.load (std::memory_order_relaxed); }
    double getLivePeakDb() const     { return livePeakDb.load (std::memory_order_relaxed); }

    int getSavedPresetVolume (int pc) const;
    void setSavedPresetVolume (int pc, int ccValue);

    juce::String getPresetLabel (int pc) const;
    void setPresetLabel (int pc, const juce::String& label);

    std::atomic<int> paramValues[TonexMidi::NumParams];
    std::atomic<bool> blockStates[TonexMidi::NumBlocks];

    std::atomic<float> liveLufs { -120.0f }, liveRms { -120.0f };
    std::atomic<float> refLufs { -120.0f }, refRms { -120.0f };
    std::atomic<int> midiChannel { 1 };
    std::atomic<int> skinTheme { static_cast<int> (SkinTheme::White) };

private:
    double computeGatedSafe (const std::array<float, maxBlocks>& src, double offset) const;

    std::array<float, maxBlocks> lufsBlocks {}, rmsBlocks {};
    std::array<double, 4> liveK {}, liveR {};
    std::array<std::atomic<float>, 30> recent {};
    int recentIndex = 0;

    std::atomic<int> count { 0 };
    std::atomic<uint32_t> measureGen { 0 };
    std::atomic<bool> measuring { false }, resetRequest { false };
    std::atomic<float> livePeakDb { -120.0f }, measuredPeakDb { -120.0f };

    std::array<std::atomic<int>, 128> presetVolumes {};
    mutable juce::CriticalSection presetNameLock;
    std::array<juce::String, 128> presetNames {};

    KFilter filter[2];
    double sumK = 0, sumR = 0, blockPeak = 0;
    int blockSize = 4800, filled = 0, liveIndex = 0;
};
