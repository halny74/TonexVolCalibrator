#pragma once
#include <JuceHeader.h>

namespace TonexMidi
{
    // Domyslne numery CC dla pedalu TONEX (zgodne ze standardowa specyfikacja MIDI TONEX Pedal).
    // W razie roznic w firmware mozna je łatwo skorygowac w tym jednym miejscu.
    enum ParamIndex
    {
        Gain = 0,
        Bass,
        Mid,
        Treble,
        Presence,
        Depth,
        Mix,
        ModelVol,
        NumParams
    };

    enum BlockIndex
    {
        NoiseGate = 0,
        Comp,
        Modulation,
        Delay,
        Reverb,
        NumBlocks
    };

    struct CcDef { const char* name; int cc; int defaultValue; };

    inline constexpr CcDef params[NumParams] = {
        { "GAIN",      102, 64 },
        { "BASS",       23, 64 },
        { "MID",        25, 64 },
        { "TREBLE",     28, 64 },
        { "PRESENCE",   29, 64 },
        { "DEPTH",      30, 64 },
        { "MIX",        31, 64 },
        { "MODEL VOL", 103, 64 }
    };

    inline constexpr CcDef blocks[NumBlocks] = {
        { "NOISE GATE", 14, 0 },
        { "COMP",       18, 0 },
        { "MODULATION", 32, 0 },
        { "DELAY",       2, 0 },
        { "REVERB",     75, 0 }
    };

    inline juce::String getCcName (int cc)
    {
        for (const auto& p : params)
            if (p.cc == cc) return p.name;
        for (const auto& b : blocks)
            if (b.cc == cc) return juce::String (b.name) + " (On/Off)";

        switch (cc)
        {
            case 0:   return "Bank Select MSB";
            case 7:   return "Master Volume";
            case 11:  return "Expression Pedal";
            case 32:  return "Bank Select LSB";
            case 64:  return "Sustain / Tap";
            default:  return "Param CC " + juce::String (cc);
        }
    }

    inline juce::String formatBankPreset (int pc)
    {
        const int bank = (pc / 3) + 1;
        const char slot = static_cast<char> ('A' + (pc % 3));
        return "Bank " + juce::String (bank) + juce::String::charToString (slot);
    }

    inline juce::String describeMidiMessage (int status, int data1, int data2)
    {
        const int type = status & 0xF0;
        const int ch   = (status & 0x0F) + 1;
        if (type == 0xC0)
            return "Preset Change -> " + formatBankPreset (data1) + "  (Ch " + juce::String (ch) + ")";
        if (type == 0xB0)
            return getCcName (data1) + " = " + juce::String (data2)
                 + " (" + juce::String (data2 * 10.0 / 127.0, 1) + ")  (Ch " + juce::String (ch) + ")";
        return "MIDI Status " + juce::String (status) + "  (Ch " + juce::String (ch) + ")";
    }
}
