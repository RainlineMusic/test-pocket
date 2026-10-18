#pragma once
#include "TrialLicense.h"
#include "trial_fixture.h"
#include <iostream>
#include <cstdlib>
namespace rainlinetrial {
struct StateTestAccess {
    static void sync(State& state,int64_t wall,int64_t ticks=monotonicMs()){state.syncFromDisk(ticks,wall);}
    static int64_t lease(const State& state){return state.leaseDeadline.load();}
    static bool save(State& state){return state.store(state.current,state.highWater);}
    static int64_t loadedRevision(const State& state){return state.current.revision;}
    static bool naturalExpiryCheckDue(State& state){state.endDeadline.store(monotonicMs()-1);state.nextCheck=monotonicMs()+43200000;state.lastRequest=monotonicMs()-300001;return state.checkDue(monotonicMs(),false);}
    template<class T> static State& state(T& license){return license.trial;}
    static void clear(State& state){state.setSuspended(true);state.current={};state.used.store(false);state.terminal.store(false);state.clockBlocked.store(false);state.directory.getChildFile("trial.state").deleteFile();state.directory.getChildFile("trial.used").deleteFile();state.setSuspended(false);}

    static bool accept(State& state,const Permit& permit){return state.install(permit);}
    static void lapseLease(State& state){state.leaseDeadline.store(monotonicMs()-1);}
    static void lapseEnd(State& state){state.endDeadline.store(monotonicMs()-1);}
};
}
inline void runTrialTests(const juce::String& product,const char* activeToken,const char* expiredToken,const char* paidToken,const char* productionModulus){
    auto require=[](bool condition,const char* label){if(!condition){std::cerr<<"FAIL trial: "<<label<<'\n';std::abort();}std::cout<<"PASS trial: "<<label<<'\n';};
    using namespace rainlinetrial;
    require(responseError("trial_not_configured",503)!=responseError({},0),"server setup error is distinct from an internet outage");
    require(responseError("rate_limited",429).containsIgnoreCase("wait"),"rate-limit response explains retry");
    const auto permit=verifyPermit(activeToken,product,trialfixture::device,trialfixture::modulus,trialfixture::nonce);
    const auto ended=verifyPermit(expiredToken,product,trialfixture::device,trialfixture::modulus,trialfixture::nonce);
    require(permit.valid&&!permit.expired&&ended.valid&&ended.expired,"PHP signatures and terminal status match C++");
    require(!verifyPermit(activeToken,product,trialfixture::device,productionModulus).valid,"fixture key cannot authorize production");
    require(!verifyPermit(activeToken,product=="DuckPocket"?"ClipPocket":"DuckPocket",trialfixture::device,trialfixture::modulus).valid,"product isolation");
    require(!verifyPermit(activeToken,product,"another-device",trialfixture::modulus).valid,"device isolation");
    require(!verifyPermit(activeToken,product,trialfixture::device,trialfixture::modulus,juce::String::repeatedString("b",32)).valid,"old response cannot answer a fresh request nonce");
    auto tampered=juce::String(activeToken).replace("|active|","|expired|");
    require(!verifyPermit(tampered,product,trialfixture::device,trialfixture::modulus).valid,"status tampering rejected");
    require(!verifyPermit(paidToken,product,trialfixture::device,trialfixture::modulus).valid,"paid token cannot be interpreted as trial");
    const auto before=restoreWindow(permit,permit.issued,permit.issued,1000);
    require(before.lease==1000+86400000&&before.end==1000+(permit.end-permit.issued)*1000,"restored permission is capped at lease and original seven days");
    require(restoreWindow(permit,permit.lease,permit.issued,1000).lease==1000,"24-hour boundary requires internet");
    require(restoreWindow(permit,permit.end,permit.issued,1000).end==1000,"seven-day boundary ends processing");
    require(restoreWindow(permit,permit.issued-1000,permit.issued,1000).rollback,"clock rollback requires online verification");
    require(restoreWindow(permit,permit.issued+100,permit.issued+1000,1000).rollback,"persisted high-water clock is enforced");
    const auto dir=juce::File::getSpecialLocation(juce::File::tempDirectory).getNonexistentChildFile("rainline-trial-test",{},true);dir.createDirectory();
    {
        State state(dir,product,trialfixture::device,"https://example.invalid/api/v1/activate",trialfixture::modulus);
        juce::String error;require(!state.start(false,error)&&!state.busy(),"unchecked agreement starts no network request");
        require(StateTestAccess::accept(state,permit)&&state.usable()&&state.hasStarted(),"verified permit activates and persists");
        require(dir.getChildFile("trial.used").existsAsFile()&&dir.getChildFile("trial.state").existsAsFile(),"separate used marker and state are saved");
        state.setSuspended(true);state.onOpen();state.poll();
        require(!state.busy()&&!state.usable()&&!state.start(true,error),"paid activation disables trial use, starts and background checks");
        state.setSuspended(false);require(state.usable(),"suspension preserves original trial dates");
        StateTestAccess::lapseLease(state);require(!state.usable()&&!state.expired(),"offline lease lapse blocks processing without consuming remaining trial");
        require(StateTestAccess::accept(state,permit)&&state.usable(),"valid online confirmation restores remaining trial");
        StateTestAccess::lapseEnd(state);require(!state.usable()&&state.expired(),"expiry enforced without GUI timer callbacks");
        require(StateTestAccess::accept(state,ended)&&state.expired()&&!state.usable(),"signed expiry is terminal");
        require(!state.start(true,error)&&!state.busy(),"expired local marker blocks trial start");
    }
    dir.getChildFile("trial.state").deleteFile();
    {
        State state(dir,product,trialfixture::device,"https://example.invalid/api/v1/activate",trialfixture::modulus);
        require(state.hasStarted()&&state.expired(),"deleting only state cannot remove used-trial marker");
    }
    dir.deleteRecursively();
}
