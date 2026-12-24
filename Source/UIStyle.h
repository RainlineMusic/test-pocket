#pragma once
#include <JuceHeader.h>
#include <BinaryData.h>
enum class PocketTheme { Neon, Amber, SolidDark, SolidWhite, Graphite };
inline PocketTheme savedTheme(const juce::String& name) {
    if(name=="neon")return PocketTheme::Neon;
    if(name=="amber")return PocketTheme::Amber;
    if(name=="solidDark" || name=="solidWhite")return PocketTheme::SolidDark;
    // The former "clip" preference and new installs both use Graphite.
    return PocketTheme::Graphite;
}
struct PocketTokens {
    juce::Colour chassis,raised,glass,ink,muted,border,major,minor,key,out,neutral,brand;
    static juce::Colour gainColour(PocketTheme theme){
        return theme==PocketTheme::Graphite?juce::Colour(0xffef605b):forTheme(theme).out;
    }
    static PocketTokens forTheme(PocketTheme theme){
        using C=juce::Colour;
        switch(theme){
        case PocketTheme::Graphite:return {C(0xff292a2e),C(0xff45464c),C(0xff27282b),C(0xffeff0f4),C(0xffcfd0d4),C(0xff505157),C(0xff65676b),C(0xff36373b),C(0xffe6d3a6),C(0xfff6f7fa),C(0xfffafafd),C(0xffe5e6ea)};
        case PocketTheme::Neon:return {C(0xff10161d),C(0xff1c2530),C(0xff0b1118),C(0xffe5eaf0),C(0xffa8b2bf),C(0xff36404d),C(0xff394957),C(0xff24313e),C(0xff63ccd6),C(0xffbca1f3),C(0xffb7c0cd),C(0xffe5bb68)};

        case PocketTheme::Amber:return {C(0xff211c17),C(0xff302820),C(0xff171410),C(0xffeee4d8),C(0xffbdb0a1),C(0xff514538),C(0xff514739),C(0xff342d25),C(0xffcfa96d),C(0xffe78555),C(0xffbeb2a4),C(0xffc6ad78)};
        case PocketTheme::SolidWhite: // migrate removed theme to Dark
        case PocketTheme::SolidDark:default:return {C(0xff151d25),C(0xff263341),C(0xff14191f),C(0xffd9e3ee),C(0xffadb9c7),C(0xff3e4c5b),C(0xff46515b),C(0xff293642),C(0xffccb078),C(0xffa9cbee),C(0xffeef5ff),C(0xffc1d2e3)};
        }
    }
};
// Release native font resources with the last GUI owner, before module unload.
struct DuckGuiFonts {
    juce::Typeface::Ptr sans=juce::Typeface::createSystemTypefaceFor(BinaryData::InterRegular_ttf,BinaryData::InterRegular_ttfSize);
    juce::Typeface::Ptr strong=juce::Typeface::createSystemTypefaceFor(BinaryData::InterMedium_ttf,BinaryData::InterMedium_ttfSize);
    juce::Typeface::Ptr geist;
};
inline juce::Font pocketFont(float size,bool mono=false,bool medium=false){
    juce::ignoreUnused(mono);
    juce::SharedResourcePointer<DuckGuiFonts> fonts;
    return juce::Font(juce::FontOptions(medium?fonts->strong:fonts->sans).withHeight(juce::jmax(11.f,size)));
}
