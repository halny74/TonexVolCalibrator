#pragma once
#include <JuceHeader.h>

enum class SkinTheme { White = 0, Black = 1, Silver = 2 };

struct ThemePalette
{
    juce::Colour headerBg;
    juce::Colour chassisBg;
    juce::Colour panelBg;
    juce::Colour panelBorder;
    juce::Colour textMain;
    juce::Colour textSub;
    juce::Colour accent;
    juce::Colour buttonBg;
    juce::Colour buttonText;
    juce::Colour knobBody;
    juce::Colour knobRing;
    juce::Colour knobTick;
    juce::Colour lcdBg;
    juce::Colour lcdUnlit;
    juce::Colour lcdLitAmber;
    juce::Colour lcdLitGreen;
    juce::Colour lcdLitRed;
    juce::Colour logBg;
    juce::Colour logText;
};

inline ThemePalette getPalette (SkinTheme theme)
{
    switch (theme)
    {
        case SkinTheme::Black:
            return {
                juce::Colour (0xff15171b), juce::Colour (0xff1d2026), juce::Colour (0xff252932),
                juce::Colour (0xff3a404d), juce::Colour (0xfff3f4f6), juce::Colour (0xff9ca3af),
                juce::Colour (0xff3b82f6), juce::Colour (0xff313642), juce::Colour (0xfff3f4f6),
                juce::Colour (0xff2d313b), juce::Colour (0xff14161a), juce::Colour (0xffe5e7eb),
                juce::Colour (0xff0b0c0e), juce::Colour (0xff2b261b), juce::Colour (0xfff59e0b),
                juce::Colour (0xff22c55e), juce::Colour (0xffef4444), juce::Colour (0xff16191f),
                juce::Colour (0xff38bdf8)
            };
        case SkinTheme::Silver:
            return {
                juce::Colour (0xff2b2e33), juce::Colour (0xffcfd3da), juce::Colour (0xffdfe2e8),
                juce::Colour (0xff9aa1ad), juce::Colour (0xff181a1f), juce::Colour (0xff4b5563),
                juce::Colour (0xff1d4ed8), juce::Colour (0xffc5cad3), juce::Colour (0xff181a1f),
                juce::Colour (0xffebedf1), juce::Colour (0xff8a919c), juce::Colour (0xff1f2937),
                juce::Colour (0xff0b0c0e), juce::Colour (0xff2b261b), juce::Colour (0xfff59e0b),
                juce::Colour (0xff22c55e), juce::Colour (0xffef4444), juce::Colour (0xffd2d6dd),
                juce::Colour (0xff0369a1)
            };
        case SkinTheme::White:
        default:
            return {
                juce::Colour (0xff232529), juce::Colour (0xffeef0f3), juce::Colour (0xfff8f9fb),
                juce::Colour (0xffcbd0d8), juce::Colour (0xff181a1f), juce::Colour (0xff525866),
                juce::Colour (0xff2563eb), juce::Colour (0xffe5e8ed), juce::Colour (0xff181a1f),
                juce::Colour (0xfff2f3f5), juce::Colour (0xffb8bec7), juce::Colour (0xff1f2329),
                juce::Colour (0xff0b0c0e), juce::Colour (0xff2b261b), juce::Colour (0xfff59e0b),
                juce::Colour (0xff22c55e), juce::Colour (0xffef4444), juce::Colour (0xffe5e8ed),
                juce::Colour (0xff0369a1)
            };
    }
}
