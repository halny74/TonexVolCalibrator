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
                juce::Colour (0xff15171b), // headerBg
                juce::Colour (0xff1d2026), // chassisBg
                juce::Colour (0xff252932), // panelBg
                juce::Colour (0xff3a404d), // panelBorder
                juce::Colour (0xfff3f4f6), // textMain
                juce::Colour (0xff9ca3af), // textSub
                juce::Colour (0xff3b82f6), // accent
                juce::Colour (0xff313642), // buttonBg
                juce::Colour (0xfff3f4f6), // buttonText
                juce::Colour (0xff2d313b), // knobBody
                juce::Colour (0xff14161a), // knobRing
                juce::Colour (0xffe5e7eb), // knobTick
                juce::Colour (0xff0b0c0e), // lcdBg
                juce::Colour (0xff14100a), // lcdUnlit (bardzo ciemne)
                juce::Colour (0xfff59e0b), // lcdLitAmber
                juce::Colour (0xff22c55e), // lcdLitGreen
                juce::Colour (0xffef4444), // lcdLitRed
                juce::Colour (0xff16191f), // logBg
                juce::Colour (0xff38bdf8)  // logText
            };

        case SkinTheme::Silver:
            return {
                juce::Colour (0xff2b2e33), // headerBg
                juce::Colour (0xffcfd3da), // chassisBg
                juce::Colour (0xffdfe2e8), // panelBg
                juce::Colour (0xff9aa1ad), // panelBorder
                juce::Colour (0xff181a1f), // textMain
                juce::Colour (0xff4b5563), // textSub
                juce::Colour (0xff1d4ed8), // accent
                juce::Colour (0xffc5cad3), // buttonBg
                juce::Colour (0xff181a1f), // buttonText
                juce::Colour (0xffebedf1), // knobBody
                juce::Colour (0xff8a919c), // knobRing
                juce::Colour (0xff1f2937), // knobTick
                juce::Colour (0xff0b0c0e), // lcdBg
                juce::Colour (0xff14100a), // lcdUnlit (bardzo ciemne)
                juce::Colour (0xfff59e0b), // lcdLitAmber
                juce::Colour (0xff22c55e), // lcdLitGreen
                juce::Colour (0xffef4444), // lcdLitRed
                juce::Colour (0xffd2d6dd), // logBg
                juce::Colour (0xff0369a1)  // logText
            };

        case SkinTheme::White:
        default:
            return {
                juce::Colour (0xff232529), // headerBg
                juce::Colour (0xffeef0f3), // chassisBg
                juce::Colour (0xfff8f9fb), // panelBg
                juce::Colour (0xffcbd0d8), // panelBorder
                juce::Colour (0xff181a1f), // textMain
                juce::Colour (0xff525866), // textSub
                juce::Colour (0xff2563eb), // accent
                juce::Colour (0xffe5e8ed), // buttonBg
                juce::Colour (0xff181a1f), // buttonText
                juce::Colour (0xfff2f3f5), // knobBody
                juce::Colour (0xffb8bec7), // knobRing
                juce::Colour (0xff1f2329), // knobTick
                juce::Colour (0xff0b0c0e), // lcdBg
                juce::Colour (0xff14100a), // lcdUnlit (bardzo ciemne)
                juce::Colour (0xfff59e0b), // lcdLitAmber
                juce::Colour (0xff22c55e), // lcdLitGreen
                juce::Colour (0xffef4444), // lcdLitRed
                juce::Colour (0xffe5e8ed), // logBg
                juce::Colour (0xff0369a1)  // logText
            };
    }
}
