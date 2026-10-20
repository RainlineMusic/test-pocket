#pragma once
#include "UserDefaults.h"
#include "update_fixture.h"
#include <cstdlib>
// Tests leave the user's startup preferences untouched, including absent files.
struct ScopedDefaultSettings {
    ScopedUpdateTestIsolation updateIsolation;
    struct SuiteLock {
        juce::InterProcessLock lock{"RainlineMusic.DuckPocket.preference-tests"};
        SuiteLock(){if(!lock.enter(60000))std::abort();}
        ~SuiteLock(){lock.exit();}
    } suiteLock;
    juce::File file{pocket::UserDefaults::options().getDefaultFile()};
    bool existed=file.existsAsFile();juce::String original=file.loadFileAsString();
    ScopedDefaultSettings(){pocket::UserDefaults::setLookahead(2);pocket::UserDefaults::setPercentage(true);pocket::UserDefaults::setGraphWindow(1.);}
    ~ScopedDefaultSettings(){if(existed)file.replaceWithText(original);else file.deleteFile();}
};
