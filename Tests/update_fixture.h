#pragma once
#include "UpdateService.h"
struct DuckUpdateTestAccess {
    static void suppressProduction(bool value = true) { pocket::updates::Service::suppressProductionForTests.store(value); }
    static void wake(pocket::updates::Service& service) { service.wake(); }
    static void setNotice(const std::shared_ptr<pocket::updates::EditorState>& view, const juce::String& version) {
        std::shared_ptr<const pocket::updates::Notice> notice=std::make_shared<const pocket::updates::Notice>(pocket::updates::Notice{version});
        std::atomic_store(&view->notice,notice);
    }
};
struct ScopedUpdateTestIsolation {
    ScopedUpdateTestIsolation(){DuckUpdateTestAccess::suppressProduction();}
    ~ScopedUpdateTestIsolation(){DuckUpdateTestAccess::suppressProduction(false);}
};
