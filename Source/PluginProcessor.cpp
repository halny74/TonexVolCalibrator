#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>

TonexVolCalibratorAudioProcessor::TonexVolCalibratorAudioProcessor()
    : AudioProcessor (BusesProperties()
                      .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                      .withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
    for (auto& v : presetVolumes) v.store (-1, std::memory_order_relaxed);
    for (auto& r : recent)        r.store (0.0f, std::memory_order_relaxed);

    for (int i = 0; i < TonexMidi::NumParams; ++i)
        paramValues[i].store (TonexMidi::params[i].defaultValue, std::memory_order_relaxed);
    for (int i = 0; i < TonexMidi::NumBlocks; ++i)
        blockStates[i].store (false, std::memory_order_relaxed);
}

bool TonexVolCalibratorAudioProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto in = l.getMainInputChannelSet();
    return in == l.getMainOutputChannelSet()
        && (in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo());
}

void TonexVolCalibratorAudioProcessor::prepareToPlay (double fs, int)
{
    for (auto& f : filter) f.prepare (fs);
    blockSize = juce::jmax (1, juce::roundToInt (fs * 0.1));
    filled = 0; sumK = sumR = 0; blockPeak = 0;
    liveK = {}; liveR = {};
    for (auto& r : recent) r.store (0.0f, std::memory_order_relaxed);
    recentIndex = 0;
    livePeakDb.store (-120.0f, std::memory_order_relaxed);
}

void TonexVolCalibratorAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int channels = juce::jmin (2, buffer.getNumChannels());
    if (channels == 0) return;

    if (resetRequest.exchange (false, std::memory_order_acq_rel))
    {
        count.store (0, std::memory_order_release);
        filled = 0; sumK = sumR = 0; blockPeak = 0;
        measuredPeakDb.store (-120.0f, std::memory_order_relaxed);
    }

    const double invChannels = 1.0 / static_cast<double> (channels);

    for (int i = 0; i < buffer.getNumSamples(); ++i)
    {
        for (int ch = 0; ch < channels; ++ch)
        {
            const double x = buffer.getSample (ch, i);
            const double ax = std::abs (x);
            if (ax > blockPeak) blockPeak = ax;

            const double k = filter[ch].process (x);
            sumK += (k * k) * invChannels;
            sumR += (x * x) * invChannels;
        }

        if (++filled < blockSize) continue;

        const double k = sumK / blockSize;
        const double r = sumR / blockSize;
        const float peakDb = (blockPeak > 1e-6)
                                 ? static_cast<float> (20.0 * std::log10 (blockPeak))
                                 : -120.0f;

        liveK[(size_t) liveIndex] = k;
        liveR[(size_t) liveIndex] = r;
        liveIndex = (liveIndex + 1) % 4;
        liveLufs.store ((float) toDb ((liveK[0] + liveK[1] + liveK[2] + liveK[3]) * 0.25, -0.691),
                        std::memory_order_relaxed);
        liveRms.store  ((float) toDb ((liveR[0] + liveR[1] + liveR[2] + liveR[3]) * 0.25, 0.0),
                        std::memory_order_relaxed);
        livePeakDb.store (peakDb, std::memory_order_relaxed);

        recent[(size_t) recentIndex].store ((float) k, std::memory_order_relaxed);
        recentIndex = (recentIndex + 1) % 30;

        if (measuring.load (std::memory_order_relaxed))
        {
            const int n = count.load (std::memory_order_relaxed);
            if (n < maxBlocks)
            {
                lufsBlocks[(size_t) n] = (float) k;
                rmsBlocks[(size_t) n]  = (float) r;
                count.store (n + 1, std::memory_order_release);

                const float prevPeak = measuredPeakDb.load (std::memory_order_relaxed);
                if (peakDb > prevPeak)
                    measuredPeakDb.store (peakDb, std::memory_order_relaxed);
            }
        }

        filled = 0; sumK = sumR = 0; blockPeak = 0;
    }
}

void TonexVolCalibratorAudioProcessor::toggleMeasure()
{
    if (! measuring.load (std::memory_order_relaxed))
    {
        measureGen.fetch_add (1, std::memory_order_acq_rel);
        count.store (0, std::memory_order_release);
        measuredPeakDb.store (-120.0f, std::memory_order_relaxed);
        resetRequest.store (true, std::memory_order_release);
        measuring.store (true, std::memory_order_release);
    }
    else
    {
        measuring.store (false, std::memory_order_release);
    }
}

void TonexVolCalibratorAudioProcessor::restartMeasure()
{
    measureGen.fetch_add (1, std::memory_order_acq_rel);
    count.store (0, std::memory_order_release);
    measuredPeakDb.store (-120.0f, std::memory_order_relaxed);
    resetRequest.store (true, std::memory_order_release);
    measuring.store (true, std::memory_order_release);
}

double TonexVolCalibratorAudioProcessor::computeGatedSafe (const std::array<float, maxBlocks>& src, double offset) const
{
    std::array<float, maxBlocks> snapshot {};
    for (int attempt = 0; attempt < 3; ++attempt)
    {
        const uint32_t genBefore = measureGen.load (std::memory_order_acquire);
        const int n = count.load (std::memory_order_acquire);
        if (n < 4) return -120.0;
        for (int i = 0; i < n; ++i) snapshot[(size_t) i] = src[(size_t) i];
        if (measureGen.load (std::memory_order_acquire) == genBefore)
            return gated (snapshot.data(), n, offset, -10.0);
    }
    return -120.0;
}

double TonexVolCalibratorAudioProcessor::measuredLufs() const { return computeGatedSafe (lufsBlocks, -0.691); }
double TonexVolCalibratorAudioProcessor::measuredRms() const  { return computeGatedSafe (rmsBlocks, 0.0); }

double TonexVolCalibratorAudioProcessor::computeRecentLufs() const
{
    std::array<float, 30> snap {};
    for (int i = 0; i < 30; ++i)
        snap[(size_t) i] = recent[(size_t) i].load (std::memory_order_relaxed);
    return gated (snap.data(), 30, -0.691, -10.0);
}

int TonexVolCalibratorAudioProcessor::getSavedPresetVolume (int pc) const
{
    if (pc < 0 || pc >= 128) return -1;
    return presetVolumes[(size_t) pc].load (std::memory_order_relaxed);
}

void TonexVolCalibratorAudioProcessor::setSavedPresetVolume (int pc, int ccValue)
{
    if (pc < 0 || pc >= 128) return;
    presetVolumes[(size_t) pc].store (juce::jlimit (0, 127, ccValue), std::memory_order_relaxed);
}

juce::String TonexVolCalibratorAudioProcessor::getPresetLabel (int pc) const
{
    if (pc < 0 || pc >= 128) return "No Preset";
    const juce::ScopedLock sl (presetNameLock);
    const auto& n = presetNames[(size_t) pc];
    return n.isNotEmpty() ? (TonexMidi::formatBankPreset (pc) + " - " + n) : TonexMidi::formatBankPreset (pc);
}

void TonexVolCalibratorAudioProcessor::setPresetLabel (int pc, const juce::String& label)
{
    if (pc < 0 || pc >= 128) return;
    const juce::ScopedLock sl (presetNameLock);
    presetNames[(size_t) pc] = label.trim();
}

void TonexVolCalibratorAudioProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    juce::XmlElement xml ("TonexVolCalibratorState");
    xml.setAttribute ("refLufs", refLufs.load());
    xml.setAttribute ("refRms", refRms.load());
    xml.setAttribute ("midiChannel", midiChannel.load());
    xml.setAttribute ("skinTheme", skinTheme.load());

    juce::String saved;
    for (int i = 0; i < 128; ++i)
    {
        const int v = presetVolumes[(size_t) i].load (std::memory_order_relaxed);
        if (v >= 0) saved << i << ":" << v << ",";
    }
    if (saved.isNotEmpty()) xml.setAttribute ("presetVolumes", saved);

    {
        const juce::ScopedLock sl (presetNameLock);
        for (int i = 0; i < 128; ++i)
            if (presetNames[(size_t) i].isNotEmpty())
                xml.setAttribute ("pname_" + juce::String (i), presetNames[(size_t) i]);
    }

    for (int i = 0; i < TonexMidi::NumParams; ++i)
        xml.setAttribute ("param_" + juce::String (i), paramValues[i].load());
    for (int i = 0; i < TonexMidi::NumBlocks; ++i)
        xml.setAttribute ("block_" + juce::String (i), blockStates[i].load() ? 1 : 0);

    copyXmlToBinary (xml, dest);
}

void TonexVolCalibratorAudioProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
    {
        refLufs.store ((float) xml->getDoubleAttribute ("refLufs", -120.0));
        refRms.store  ((float) xml->getDoubleAttribute ("refRms", -120.0));
        midiChannel.store (juce::jlimit (1, 16, xml->getIntAttribute ("midiChannel", 1)));
        skinTheme.store (juce::jlimit (0, 2, xml->getIntAttribute ("skinTheme", 0)));

        for (auto& v : presetVolumes) v.store (-1, std::memory_order_relaxed);
        const auto saved = xml->getStringAttribute ("presetVolumes");
        for (const auto& token : juce::StringArray::fromTokens (saved, ",", ""))
        {
            const int colon = token.indexOfChar (':');
            if (colon > 0)
            {
                const int pc  = token.substring (0, colon).getIntValue();
                const int val = token.substring (colon + 1).getIntValue();
                setSavedPresetVolume (pc, val);
            }
        }

        {
            const juce::ScopedLock sl (presetNameLock);
            for (int i = 0; i < 128; ++i)
                presetNames[(size_t) i] = xml->getStringAttribute ("pname_" + juce::String (i), {});
        }

        for (int i = 0; i < TonexMidi::NumParams; ++i)
            paramValues[i].store (juce::jlimit (0, 127, xml->getIntAttribute ("param_" + juce::String (i),
                                                                                TonexMidi::params[i].defaultValue)));
        for (int i = 0; i < TonexMidi::NumBlocks; ++i)
            blockStates[i].store (xml->getIntAttribute ("block_" + juce::String (i), 0) != 0);
    }
}

juce::AudioProcessorEditor* TonexVolCalibratorAudioProcessor::createEditor()
{
    return new TonexVolCalibratorAudioProcessorEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new TonexVolCalibratorAudioProcessor(); }
