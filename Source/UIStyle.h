#pragma once
#include <JuceHeader.h>
#include <BinaryData.h>
enum class PocketTheme { Neon, Amber, SolidDark, SolidWhite };
struct PocketTokens {
    juce::Colour chassis,raised,glass,ink,muted,border,major,minor,key,out,neutral,brand;
    static PocketTokens forTheme(PocketTheme theme){
        using C=juce::Colour;
        juce::ignoreUnused(theme); // Legacy enum values migrate to the one designer palette.
        return {C(0xff16181c),C(0xff262b34),C(0xff0c0d0e),C(0xffced6e2),C(0xff8f949c),C(0xff52656d),C(0x33ffffff),C(0x19ffffff),C(0xffbc8b45),C(0xff9aaecf),C(0xfff5f8ff),C(0xff9aaecf)};
    }
};
inline juce::Font pocketFont(float size,bool mono=false,bool medium=false){
    juce::ignoreUnused(mono);
    static auto sans=juce::Typeface::createSystemTypefaceFor(BinaryData::InterRegular_ttf,BinaryData::InterRegular_ttfSize);
    static auto strong=juce::Typeface::createSystemTypefaceFor(BinaryData::InterMedium_ttf,BinaryData::InterMedium_ttfSize);
    return juce::Font(juce::FontOptions(medium?strong:sans).withHeight(juce::jmax(5.f,size)));
}
