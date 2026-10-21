#include "UpdateService.h"
#include "update_fixture.h"
#include <iostream>
#include <thread>
#include <chrono>
#include <cstdlib>
using namespace pocket::updates;
static void check(bool ok,const char* text){if(!ok){std::cerr<<"FAIL "<<text<<'\n';std::abort();}}
template<class F> static void until(F condition,const char* text,int timeoutMs=4000){
    const auto limit=juce::Time::getMillisecondCounterHiRes()+timeoutMs;
    while(!condition()&&juce::Time::getMillisecondCounterHiRes()<limit)std::this_thread::sleep_for(std::chrono::milliseconds(5));
    check(condition(),text);
}
static Reply response(const juce::String& version){return {200,"{\"schema_version\":1,\"product\":\"duck-pocket\",\"latest_version\":\""+version+"\"}"};}
struct FakeState {
    std::atomic<int> calls{0},cancelled{0},completed{0};
    std::atomic<juce::int64> now{1700000000000LL};
    bool block=false;
    Reply reply=response("1.10.0");
    juce::File auditDirectory;
};
class FakeTransport final : public Transport {
public:
    explicit FakeTransport(std::shared_ptr<FakeState> s):state(std::move(s)){}
    Reply get(const juce::String& url) override {
        check(url=="https://rainlinemusic.com/api/v1/plugins/duck-pocket/update?version=1.9.0&platform=windows","only current version and platform sent to the fixed HTTPS API");
        ++state->calls;
        if(state->auditDirectory!=juce::File())state->auditDirectory.getChildFile("request-"+juce::Uuid().toString()+".txt").replaceWithText(url);
        while(state->block&&!cancelled.load())std::this_thread::sleep_for(std::chrono::milliseconds(1));
        ++state->completed;
        return cancelled.load()?Reply{}:state->reply;
    }
    void cancel() override {cancelled.store(true);++state->cancelled;}
private:
    std::shared_ptr<FakeState> state;
    std::atomic<bool> cancelled{false};
};
static Service::Options options(const juce::File& dir,const std::shared_ptr<FakeState>& state){
    Service::Options o;o.stateFile=dir.getChildFile("DuckPocket.updates");o.lockName="DuckUpdateTest-"+dir.getFileName();
    o.installed="1.9.0";o.platform="windows";o.pollMs=20;
    o.clock=[state]{return state->now.load();};o.transport=[state]{return std::make_unique<FakeTransport>(state);};return o;
}
static juce::var disk(const Service::Options& o){return juce::JSON::parse(o.stateFile.loadFileAsString());}
static juce::File temp(const juce::File& root,const char* name){auto dir=root.getChildFile(name);check(dir.createDirectory().wasOk(),"temporary test folder");return dir;}
int main(int argc,char** argv){
    juce::ScopedJuceInitialiser_GUI init;ScopedUpdateTestIsolation isolation;
    if(argc==3&&juce::String(argv[1])=="--claim-worker"){
        const juce::File folder(argv[2]);auto state=std::make_shared<FakeState>();state->auditDirectory=folder;
        {Service service(options(folder,state));std::this_thread::sleep_for(std::chrono::milliseconds(350));}
        return 0;
    }
    check(!Version::parse("1.0")&&!Version::parse("1.0.0.0")&&!Version::parse("v1.0.0")&&!Version::parse("1.-1.0")&&!Version::parse("1.0.0-beta")&&!Version::parse("4294967296.0.0"),"malformed versions and overflow rejected");
    check(newerVersion(response("1.9.0"),"1.9.0").isEmpty()&&newerVersion(response("1.8.9"),"1.9.0").isEmpty(),"equal/older version silent");
    check(newerVersion(response("1.10.0"),"1.9.0")=="1.10.0","numeric three-component comparison, real returned version");
    for(auto reply:std::initializer_list<Reply>{{204,""},{0,""},{302,response("1.10.0").body},{503,response("1.10.0").body},{200,"not json"},
        {200,"{\"schema_version\":\"1\",\"product\":\"duck-pocket\",\"latest_version\":\"1.10.0\"}"},
        {200,"{\"schema_version\":true,\"product\":\"duck-pocket\",\"latest_version\":\"1.10.0\"}"},
        {200,"{\"schema_version\":1.0,\"product\":\"duck-pocket\",\"latest_version\":\"1.10.0\"}"},
        {200,"{\"schema_version\":2,\"product\":\"duck-pocket\",\"latest_version\":\"1.10.0\"}"},
        {200,"{\"schema_version\":1,\"product\":\"clip-pocket\",\"latest_version\":\"1.10.0\"}"},
        {200,"{\"schema_version\":1,\"product\":12,\"latest_version\":\"1.10.0\"}"},
        {200,"{\"schema_version\":1,\"product\":\"duck-pocket\",\"latest_version\":100}"},
        {200,response("1.10.0").body+" garbage"},{200,response("1.10.0").body.dropLastCharacters(1)+",}"},
        {200,response("1.10.0").body.replace("\"1.10.0\"","'1.10.0'")},
        {200,juce::String::repeatedString("[",1000)+response("1.10.0").body+juce::String::repeatedString("]",1000)},
        {200,response("1.10.0").body+juce::String::repeatedString(" ",4096)}})
        check(newerVersion(reply,"1.9.0").isEmpty(),"HTTP errors, 204, bad JSON, types/schema/product/size/depth are silent");
    check(newerVersion(response("1.10.0\\u0000junk"),"1.9.0").isEmpty(),"escaped NUL cannot hide an invalid version suffix");
    check(newerVersion({200,response("1.10.0").body.replace("duck-pocket","duck-pocket\\u0000other")},"1.9.0").isEmpty(),"escaped NUL cannot hide a different product");
    const auto padded=response("1.10.0").body.paddedRight(' ',responseLimit);
    check(newerVersion({200,padded},"1.9.0")=="1.10.0"&&newerVersion({200,padded+" "},"1.9.0").isEmpty(),"4096-byte boundary accepted and larger body rejected");
    check(requestUrl("1.9.0","macos").endsWith("platform=macos")&&requestUrl("1.9.0","linux").isEmpty()&&requestUrl("1&email=secret","macos").isEmpty(),"fixed platform/version-only request");
    const auto root=juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("duck-update-tests-"+juce::Uuid().toString());check(root.createDirectory().wasOk(),"test root");
    {
        auto state=std::make_shared<FakeState>();auto o=options(temp(root,"instances"),state);
        auto a=std::make_unique<Service>(o);auto b=std::make_unique<Service>(o);
        auto first=a->addEditor(),second=a->addEditor(),other=b->addEditor();first->eligible=true;second->eligible=true;other->eligible=true;
        until([&]{return Service::notice(first)||Service::notice(second)||Service::notice(other);},"new version reaches an open editor");
        check(state->calls==1,"many instances and service modules issue one GET");
        auto count=[&]{return int(bool(Service::notice(first)))+int(bool(Service::notice(second)))+int(bool(Service::notice(other)));};
        check(count()==1,"one prompt across instances/service modules");
        auto chosen=Service::notice(first)?first:(Service::notice(second)?second:other);auto* service=chosen==other?b.get():a.get();
        check(Service::notice(chosen)->version=="1.10.0","display version is taken from verified API reply");
        service->closeEditor(chosen);
        if(chosen==first)first->eligible=false;else if(chosen==second)second->eligible=false;else other->eligible=false;
        until([&]{return count()==1&&!Service::notice(chosen);},"closing editor releases lease and preserves pending availability");
        chosen=Service::notice(first)?first:(Service::notice(second)?second:other);service=chosen==other?b.get():a.get();
        const auto pressed=state->now.load();service->choose(chosen,Action::later);
        until([&]{return juce::int64(disk(o)["deferred_until_ms"])==pressed+intervalMs&&count()==0;},"Later persists six hours from click and removes other prompts");
        state->now=pressed+intervalMs-1;DuckUpdateTestAccess::wake(*a);DuckUpdateTestAccess::wake(*b);
        std::this_thread::sleep_for(std::chrono::milliseconds(70));check(state->calls==1&&count()==0,"no request or prompt before deferred deadline");
        a.reset();b.reset();
        {Service restarted(o);auto view=restarted.addEditor();view->eligible=true;std::this_thread::sleep_for(std::chrono::milliseconds(70));check(state->calls==1&&!Service::notice(view),"Later survives DAW restart");}
        state->now=pressed+intervalMs;
        {Service restarted(o);auto view=restarted.addEditor();view->eligible=true;until([&]{return Service::notice(view)!=nullptr;},"due after restart performs a new check");check(state->calls==2,"one new request after six hours");restarted.choose(view,Action::never);restarted.closeEditor(view);}
        check(bool(disk(o)["disabled"]),"Never persists even when last instance immediately unloads");
        state->now+=intervalMs*4;
        {Service restarted(o);auto view=restarted.addEditor();view->eligible=true;std::this_thread::sleep_for(std::chrono::milliseconds(100));check(state->calls==2&&!Service::notice(view),"Never disables requests and prompts after restart");}
    }
    {
        auto state=std::make_shared<FakeState>();auto o=options(temp(root,"closed-editor"),state);
        {Service service(o);until([&]{return disk(o)["latest_version"].toString()=="1.10.0";},"background check completes without any editor");}
        {Service service(o);auto editor=service.addEditor();editor->eligible=true;until([&]{return bool(Service::notice(editor));},"cached update survives restart and appears on editor open");check(state->calls==1,"opening/reopening editor never triggers a fresh GET");service.choose(editor,Action::download);until([&]{return !Service::notice(editor)&&disk(o)["latest_version"].toString().isEmpty();},"Download dismisses the persisted notice");}
    }
    for(auto reply:std::initializer_list<Reply>{{0,""},{204,""},{200,"{"},response("1.9.0"),response("1.8.0")}){
        auto state=std::make_shared<FakeState>();state->reply=reply;auto o=options(temp(root,juce::Uuid().toString().toRawUTF8()),state);
        {Service service(o);auto view=service.addEditor();view->eligible=true;until([&]{return state->completed==1;},"failed/equal/old check completed");std::this_thread::sleep_for(std::chrono::milliseconds(70));check(!Service::notice(view)&&state->calls==1,"no prompt or retry loop on unsuccessful check");}
        check(juce::int64(disk(o)["next_check_ms"])==state->now+intervalMs,"all outcomes persist the six-hour schedule");
        {Service restarted(o);std::this_thread::sleep_for(std::chrono::milliseconds(70));check(state->calls==1,"network error/204/bad JSON schedule survives restart");}
    }
    {
        auto state=std::make_shared<FakeState>();state->block=true;auto o=options(temp(root,"unload"),state);
        const auto start=juce::Time::getMillisecondCounterHiRes();
        {Service service(o);auto view=service.addEditor();view->eligible=true;until([&]{return state->calls==1;},"blocking request starts");service.closeEditor(view);view.reset();}
        check(state->cancelled>0&&state->completed==1&&juce::Time::getMillisecondCounterHiRes()-start<2000,"unload cancels and joins active request without UI callbacks");
    }
    {
        auto state=std::make_shared<FakeState>();auto o=options(temp(root,"live-disable"),state);
        Service a(o),b(o);auto x=a.addEditor(),y=b.addEditor();x->eligible=true;y->eligible=true;
        until([&]{return Service::notice(x)||Service::notice(y);},"running hosts see cached update");
        a.choose(x,Action::never);until([&]{return bool(disk(o)["disabled"])&&!Service::notice(x)&&!Service::notice(y);},"Never propagates to already-running other hosts");
        state->now+=intervalMs*2;DuckUpdateTestAccess::wake(a);DuckUpdateTestAccess::wake(b);
        std::this_thread::sleep_for(std::chrono::milliseconds(70));check(state->calls==1,"already-running other host cannot request after Never");
    }
    {
        auto state=std::make_shared<FakeState>();state->block=true;auto o=options(temp(root,"cancel-on-opt-out"),state);
        Service a(o);until([&]{return state->calls==1;},"in-flight request starts before other host opt-out");
        Service b(o);auto editor=b.addEditor();b.choose(editor,Action::never);
        until([&]{return state->completed==1&&bool(disk(o)["disabled"]);},"opt-out in another running host cancels an in-flight request");
        check(state->calls==1,"cancellation does not retry");
    }
    {
        auto state=std::make_shared<FakeState>();state->block=true;auto o=options(temp(root,"deadline"),state);
        Service service(o);
        until([&]{return state->completed==1;},"service watchdog cancels stalled HTTPS after six seconds",8000);
        check(state->cancelled>0&&state->calls==1&&juce::int64(disk(o)["next_check_ms"])==state->now+intervalMs,"watchdog preserves the six-hour schedule without retrying");
    }
    {
        const auto dir=temp(root,"separate-hosts");juce::ChildProcess first,second;
        const auto executable=juce::File::getSpecialLocation(juce::File::currentExecutableFile).getFullPathName();
        juce::StringArray args{executable,"--claim-worker",dir.getFullPathName()};
        check(first.start(args)&&second.start(args),"two separate host processes launch");
        until([&]{return !first.isRunning()&&!second.isRunning();},"separate hosts finish");
        check(first.getExitCode()==0&&second.getExitCode()==0&&dir.findChildFiles(juce::File::findFiles,false,"request-*.txt").size()==1,"cross-process persisted reservation permits only one GET");
    }
    root.deleteRecursively();
    std::cout<<"PASS update validation, scheduling, restart, global opt-out, editor lifecycle, concurrent modules/processes, cancellation\n";
}
