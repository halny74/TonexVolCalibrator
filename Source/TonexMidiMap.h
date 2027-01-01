#pragma once
#include <JuceHeader.h>

namespace TonexMidi
{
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
        { "PRESENCE",   106, 64 },
        { "DEPTH",      107, 64 },
        { "MIX",        104, 64 },
        { "MODEL VOL", 103, 64 }
    };

    inline constexpr CcDef blocks[NumBlocks] = {
        { "NOISE GATE", 14, 0 },
        { "COMP",       18, 0 },
        { "MODULATION", 32, 0 },
        { "DELAY",       2, 0 },
        { "REVERB",     75, 0 }
    };

    struct BlockSubParam
    {
        const char* name;
        int cc;
        int defaultVal;
    };

    // Podparametry otwierane przyciskiem zebatki przy kazdym bloku
    inline int getBlockSubParams (BlockIndex block, const BlockSubParam*& outPtr)
    {
        static constexpr BlockSubParam ngParams[] = {
            { "Threshold", 15, 64 },
            { "Release",   16, 64 },
            { "Depth",     17, 64 },
            { "Position",  13, 0  }
        };
        static constexpr BlockSubParam compParams[] = {
            { "Threshold", 19, 64 },
            { "Gain",      20, 64 },
            { "Attack",    21, 64 },
            { "Position",  22, 0  }
        };
        static constexpr BlockSubParam modParams[] = {
            { "Type",      33, 0  },
            { "Ch. Rate",  35, 64 },
            { "Ch. Depth", 36, 64 },
            { "Position",  31, 127 }
        };
        static constexpr BlockSubParam delayParams[] = {
            { "Type",      3,  0  },
            { "Dig. Time", 5,  64 },
            { "Dig. Fdbk", 6,  64 },
            { "Dig. Mix",  8,  64 }
        };
        static constexpr BlockSubParam revParams[] = {
            { "Type",      85, 0  },
            { "Plate Time",76, 64 },
            { "Plate Pre", 77, 32 },
            { "Plate Mix", 79, 64 }
        };

        switch (block)
        {
            case NoiseGate:  outPtr = ngParams;    return 4;
            case Comp:       outPtr = compParams;  return 4;
            case Modulation: outPtr = modParams;   return 4;
            case Delay:      outPtr = delayParams; return 4;
            case Reverb:     outPtr = revParams;   return 4;
            default:         outPtr = nullptr;     return 0;
        }
    }

    inline juce::String getCcName (int cc)
    {
        for (const auto& p : params)
            if (p.cc == cc) return p.name;
        for (const auto& b : blocks)
            if (b.cc == cc) return juce::String (b.name) + " (On/Off)";

        switch (cc)
        {
            case 1:   return "Delay Position";
            case 3:   return "Delay Type";
            case 4:   return "Delay Sync";
            case 5:   return "Delay Time";
            case 6:   return "Delay Feedback";
            case 8:   return "Delay Mix";
            case 13:  return "Gate Position";
            case 15:  return "Gate Threshold";
            case 16:  return "Gate Release";
            case 17:  return "Gate Depth";
            case 19:  return "Comp Threshold";
            case 20:  return "Comp Gain";
            case 21:  return "Comp Attack";
            case 22:  return "Comp Position";
            case 33:  return "Mod Type";
            case 34:  return "Chorus Sync";
            case 35:  return "Chorus Rate";
            case 36:  return "Chorus Depth";
            case 76:  return "Reverb Time";
            case 77:  return "Reverb Pre-Delay";
            case 79:  return "Reverb Mix";
            case 85:  return "Reverb Type";
            default:  return "Param CC " + juce::String (cc);
        }
    }

    inline juce::String formatBankPreset (int pc)
    {
        const int bank = pc / 3; // pedal liczy od 00A
        const char slot = static_cast<char> ('A' + (pc % 3));
        return "Bank " + juce::String (bank).paddedLeft ('0', 2) + juce::String::charToString (slot);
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
