#pragma once
#include <JuceHeader.h>

namespace pocket {
// User-selected startup defaults are separate from editor preferences, so an
// older open editor cannot overwrite them with its stale PropertiesFile copy.
// No file access occurs in parameter listeners, state restoration or audio.
struct UserDefaults {
    static juce::PropertiesFile::Options options(){
        juce::PropertiesFile::Options o;
        o.applicationName="DuckPocket";o.filenameSuffix="defaults";
        o.folderName="RainlineMusic";o.osxLibrarySubFolder="Application Support";
        o.millisecondsBeforeSaving=-1;return o;
    }
    struct Values {int lookahead=2;bool percentage=true;double graph=1.;};
    static Values read(double legacyGraph=1.){
        const juce::ScopedLock guard(mutex());
        juce::PropertiesFile file(options());Values v;
        v.lookahead=juce::jlimit(0,3,file.getIntValue("lookahead",2));
        v.percentage=file.getBoolValue("percentageDuration",true);
        v.graph=validGraph(file.getDoubleValue("graphWindow",legacyGraph));return v;
    }
    static juce::String theme(const juce::String& legacy){
        const juce::ScopedLock guard(mutex());
        juce::PropertiesFile file(options());
        return file.getValue("theme",legacy);
    }
    static void setTheme(const juce::String& name){write("theme",name);}
    static double graphWindow(double legacyGraph=1.){return read(legacyGraph).graph;}
    static void setLookahead(int value){write("lookahead",juce::jlimit(0,3,value));}
    static void setPercentage(bool value){write("percentageDuration",value);}
    static void setGraphWindow(double value){write("graphWindow",validGraph(value));}
private:
    static juce::CriticalSection& mutex(){static juce::CriticalSection lock;return lock;}
    static double validGraph(double value){
        for(double allowed:{.1,.25,.5,1.,2.,5.})if(std::abs(value-allowed)<1.e-6)return allowed;
        return 1.;
    }
    static void write(const char* key,const juce::var& value){
        const juce::ScopedLock guard(mutex());
        // Serialize read/modify/write across separate hosts, not just editors.
        juce::InterProcessLock lock("RainlineMusic.DuckPocket.defaults");
        if(!lock.enter(1000))return;
        {juce::PropertiesFile file(options());file.setValue(key,value);file.saveIfNeeded();}
        lock.exit();
    }
};
}
