#pragma once
#include <JuceHeader.h>
#include <chrono>

namespace rainlinetrial {
inline constexpr const char* termsVersion="2026-10-18-trial-v1";
inline int64_t monotonicMs() noexcept {return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();}
inline int64_t utcSeconds() noexcept {return std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();}
inline juce::String platformName(){
#if JUCE_WINDOWS
    return "windows";
#elif JUCE_MAC
    return "macos";
#else
    return "linux";
#endif
}
inline juce::String responseError(const juce::String& error,int status){
    if(error=="trial_not_configured")return "Trial server setup is incomplete. Please contact support.";
    if(error=="accept_trial_terms")return "Please update the plug-in to accept the current trial terms.";
    if(error=="trial_not_started")return "Trial record was not found. Please contact support.";
    if(error=="rate_limited"||status==429)return "Too many trial requests. Please wait a minute and retry.";
    if(status==200)return "Invalid trial server response. Please contact support.";
    if(status>=500)return "Trial server is temporarily unavailable. Please try again later.";
    return "Cannot verify trial status. Please connect to the internet.";
}
struct Permit {
    juce::String token,id,device,nonce;
    int64_t start=0,end=0,issued=0,lease=0;
    bool valid=false,expired=false,revoked=false,modern=false;
    int64_t revision=0;
};
inline Permit verifyPermit(const juce::String& token,const juce::String& product,const juce::String& device,const char* modulus,const juce::String& nonce={}){
    Permit result;
    if(token.length()>1200||token.containsAnyOf("\r\n\t "))return result;
    const auto fields=juce::StringArray::fromTokens(token,"|","");
    const bool modern=fields.size()==12&&fields[0]=="TR2";
    if((!modern&&(fields.size()!=11||fields[0]!="TR1"))||fields[1]!=product||fields[3]!=device||fields[2].length()!=36||juce::Uuid(fields[2]).toDashedString()!=fields[2])return result;
    if(fields[8].length()!=32||!fields[8].containsOnly("0123456789abcdef")||(nonce.isNotEmpty()&&fields[8]!=nonce))return result;
    if(fields[9]!="active"&&fields[9]!="expired"&&(!modern||fields[9]!="revoked"))return result;
    int64_t revision=0;
    if(modern){if(fields[10].isEmpty()||fields[10].length()>10||!fields[10].containsOnly("0123456789"))return result;revision=fields[10].getLargeIntValue();if(revision<1||revision>2147483647)return result;}
    for(int i=4;i<=7;++i)if(fields[i].length()!=10||!fields[i].containsOnly("0123456789"))return result;
    const auto start=fields[4].getLargeIntValue(),end=fields[5].getLargeIntValue(),issued=fields[6].getLargeIntValue(),lease=fields[7].getLargeIntValue();
    const bool expired=fields[9]=="expired",revoked=fields[9]=="revoked";
    if(start<1600000000||end<=start||(!modern&&end-start!=604800)||issued<start||lease>end||(!expired&&!revoked&&(issued>=end||lease<=issued||lease-issued>86400))||(expired&&(issued<end||lease!=end))||(revoked&&lease>issued))return result;
    const auto sig=fields[modern?11:10];if(sig.length()!=512||!sig.containsOnly("0123456789abcdef"))return result;
    const auto payload=token.upToLastOccurrenceOf("|",false,false);
    const auto hash=juce::SHA256(payload.toRawUTF8(),size_t(payload.getNumBytesAsUTF8())).toHexString();
    juce::String encoded="0001";for(int i=0;i<202;++i)encoded+="ff";encoded+="003031300d060960864801650304020105000420"+hash;
    juce::BigInteger value,n,e,expected;value.parseString(sig,16);n.parseString(modulus,16);e=65537;expected.parseString(encoded,16);
    if(value.isZero()||value>=n)return result;value.exponentModulo(e,n);if(value!=expected)return result;
    result.token=token;result.id=fields[2];result.device=device;result.nonce=fields[8];result.start=start;result.end=end;result.issued=issued;result.lease=lease;result.expired=expired;result.revoked=revoked;result.modern=modern;result.revision=revision;result.valid=true;return result;
}
inline bool permitFollows(const Permit& current,const Permit& next){
    if(!next.valid)return false;
    if(!current.valid)return true;
    if(next.id!=current.id||next.device!=current.device||next.start!=current.start)return false;
    if(current.modern&&!next.modern)return false;
    if(next.modern){
        if(next.revision<current.revision)return false;
        if(next.revision==current.revision&&(next.end!=current.end||(current.revoked&&!next.revoked)||(current.expired&&!next.expired)))return false;
        return true;
    }
    return next.end==current.end;
}
inline bool newerPermit(const Permit& candidate,const Permit& current){
    if(!candidate.valid)return false;
    if(!current.valid)return true;
    if(candidate.revision!=current.revision)return candidate.revision>current.revision;
    if(candidate.issued!=current.issued)return candidate.issued>current.issued;
    return candidate.revoked||candidate.expired;
}
struct Window {int64_t lease=0,end=0;bool rollback=false;};
inline Window restoreWindow(const Permit& permit,int64_t wall,int64_t highWater,int64_t ticks){
    Window w;w.rollback=wall+300<highWater||wall+300<permit.issued;
    const auto now=juce::jmax(wall,highWater,permit.issued);
    w.lease=ticks+juce::jmax(int64_t(0),permit.lease-now)*1000;
    w.end=ticks+juce::jmax(int64_t(0),permit.end-now)*1000;return w;
}
class Request final : private juce::Thread {
public:
    Request(juce::String api,juce::String product,juce::String device,bool start):Thread("Rainline trial"),nonce(juce::Uuid().toString().removeCharacters("-")),endpoint(std::move(api)){
        auto o=std::make_unique<juce::DynamicObject>();o->setProperty("product",product);o->setProperty("device",device);o->setProperty("nonce",nonce);o->setProperty("action",start?"start":"check");o->setProperty("platform",platformName());o->setProperty("protocol",2);
        if(start){o->setProperty("accepted",true);o->setProperty("terms_version",termsVersion);}body=juce::JSON::toString(juce::var(o.release()),true);startThread();
    }
    ~Request() override {signalThreadShouldExit();std::shared_ptr<juce::WebInputStream> s;{const juce::ScopedLock l(lock);s=stream;}if(s)s->cancel();stopThread(-1);}
    const juce::String nonce;
    std::atomic<bool> done{false};juce::String token,error;int status=0;
private:
    juce::String endpoint,body;juce::CriticalSection lock;std::shared_ptr<juce::WebInputStream> stream;
    void run() override {
        auto s=std::make_shared<juce::WebInputStream>(juce::URL(endpoint).withPOSTData(body),true);
        s->withCustomRequestCommand("POST").withExtraHeaders("Content-Type: application/json\r\nAccept: application/json\r\n").withConnectionTimeout(5000).withNumRedirectsToFollow(0);
        {const juce::ScopedLock l(lock);stream=s;}
        if(threadShouldExit()){s->cancel();done.store(true,std::memory_order_release);return;}
        if(s->connect(nullptr)){
            status=s->getStatusCode();
            juce::MemoryOutputStream response;std::array<char,512> buffer{};
            while(!threadShouldExit()&&!s->isExhausted()&&response.getDataSize()<=8192){const auto n=s->read(buffer.data(),int(buffer.size()));if(n<=0)break;response.write(buffer.data(),size_t(n));}
            if(!threadShouldExit()&&!s->isError()&&s->isExhausted()&&response.getDataSize()<=8192){
                const auto json=juce::JSON::parse(response.toString());if(auto* o=json.getDynamicObject()){if(s->getStatusCode()==200)token=o->getProperty("token").toString();else error=o->getProperty("error").toString();}
            }
        }
        done.store(true,std::memory_order_release);
    }
};
struct StateTestAccess;
class State {
public:
    State(juce::File folder,juce::String productId,juce::String deviceCode,juce::String activationApi,const char* publicKey)
        :directory(std::move(folder)),product(std::move(productId)),device(std::move(deviceCode)),modulus(publicKey),diskLock("RainlineTrial-"+juce::SHA256(directory.getFullPathName().toRawUTF8(),size_t(directory.getFullPathName().getNumBytesAsUTF8())).toHexString().substring(0,24)){
        if(activationApi.endsWith("/activate"))endpoint=activationApi.dropLastCharacters(8)+"trial";
        load();
    }
    bool usable() const noexcept {return !suspended.load(std::memory_order_acquire)&&used.load(std::memory_order_acquire)&&!clockBlocked.load(std::memory_order_acquire)&&!terminal.load(std::memory_order_acquire)&&monotonicMs()<leaseDeadline.load(std::memory_order_acquire)&&monotonicMs()<endDeadline.load(std::memory_order_acquire);}
    bool hasStarted() const noexcept{return used.load(std::memory_order_acquire);}
    bool expired() const noexcept{return terminal.load(std::memory_order_acquire)||(hasStarted()&&!clockBlocked.load(std::memory_order_acquire)&&monotonicMs()>=endDeadline.load(std::memory_order_acquire));}
    bool busy() const {return request!=nullptr;}
    void onOpen() noexcept{if(!suspended.load(std::memory_order_acquire))wanted.store(true,std::memory_order_release);}
    void setSuspended(bool value){
        suspended.store(value,std::memory_order_release);
        if(value){wanted.store(false,std::memory_order_release);request.reset();}
    }
    juce::String status() const {
        if(current.revoked)return "Trial revoked.";
        if(expired())return "Trial has ended.";
        if(hasStarted()&&!usable()&&message.isEmpty())return "Cannot verify trial status. Please connect to the internet.";
        return message;
    }
    bool start(bool accepted,juce::String& error){
        if(suspended.load(std::memory_order_acquire)){error="A purchased licence is already active.";return false;}
        if(expired()){error=status();return false;}
        if(hasStarted()){wanted.store(true,std::memory_order_release);error=status();return true;}
        if(!accepted){error="Please accept the trial terms.";return false;}
        return launch(true,error);
    }
    void poll(){
        if(suspended.load(std::memory_order_acquire))return;
        const auto ticks=monotonicMs();
        const bool opened=wanted.exchange(false,std::memory_order_acq_rel);
        if(opened||ticks>=syncAt){syncFromDisk(ticks,utcSeconds());syncAt=ticks+2000;}
        if(request){
            if(!request->done.load(std::memory_order_acquire)&&ticks-requestAt>10000){request.reset();message=responseError({},0);nextCheck=ticks+60000;}
            else if(request->done.load(std::memory_order_acquire)){
                const auto permit=verifyPermit(request->token,product,device,modulus,request->nonce);
                if(permitFollows(current,permit)){
                    if(!install(permit)) {message="Cannot save trial permission. Check folder permissions.";nextCheck=ticks+60000;}
                }else {
                    message=responseError(request->error,request->status);nextCheck=ticks+60000;
                }
                request.reset();
            }
        }
        if(current.valid&&usable()&&ticks-saveAt>=60000){highWater=juce::jmax(highWater,serverAt+(ticks-serverTicks)/1000);store(current,highWater);saveAt=ticks;}
        if(checkDue(ticks,opened)){juce::String error;launch(false,error);}
    }
private:
    friend struct StateTestAccess;
    bool checkDue(int64_t ticks,bool opened) const {
        return !request&&hasStarted()&&((opened&&ticks-lastRequest>=30000)||ticks>=nextCheck||(!terminal.load(std::memory_order_acquire)&&expired()&&ticks-lastRequest>=300000));
    }
    bool install(const Permit& permit){
        if(!permitFollows(current,permit)||!store(permit,permit.issued))return false;
        current=permit;used.store(true,std::memory_order_release);terminal.store(permit.expired||permit.revoked,std::memory_order_release);clockBlocked.store(false,std::memory_order_release);
        const auto base=monotonicMs();serverAt=permit.issued;serverTicks=base;highWater=permit.issued;
        leaseDeadline.store(base+juce::jmax(int64_t(0),permit.lease-permit.issued)*1000,std::memory_order_release);
        endDeadline.store(base+juce::jmax(int64_t(0),permit.end-permit.issued)*1000,std::memory_order_release);
        message={};nextCheck=base+((permit.expired||permit.revoked)?300000:43200000);saveAt=base;return true;
    }
    juce::File directory;juce::String product,device,endpoint;const char* modulus;
    Permit current;std::unique_ptr<Request> request;juce::InterProcessLock diskLock;
    std::atomic<bool> used{false},terminal{false},clockBlocked{false},wanted{false},suspended{false};
    std::atomic<int64_t> leaseDeadline{0},endDeadline{0};
    int64_t highWater=0,serverAt=0,serverTicks=0,nextCheck=0,saveAt=0,requestAt=0,lastRequest=-30000,syncAt=0;
    juce::String message;
    bool launch(bool start,juce::String& error){
        if(request){error="Trial verification is already in progress.";return false;}
        if(device.isEmpty()||!endpoint.startsWith("https://")){error="Trial activation is unavailable. Contact support.";return false;}
        requestAt=lastRequest=monotonicMs();request=std::make_unique<Request>(endpoint,product,device,start);message=start?"Starting trial...":"Checking trial...";return true;
    }
    static bool write(const juce::File& file,const juce::String& data){juce::TemporaryFile temp(file);return temp.getFile().replaceWithText(data)&&temp.overwriteTargetFileWithTemporary();}
    struct DiskGuard {
        juce::InterProcessLock& lock;bool locked;
        explicit DiskGuard(juce::InterProcessLock& value):lock(value),locked(lock.enter(0)){}
        ~DiskGuard(){if(locked)lock.exit();}
    };
    struct Stored {Permit permit;int64_t seen=0;};
    Stored readStored(){
        Stored stored;const auto file=directory.getChildFile("trial.state");
        if(file.getSize()<=2048){const auto json=juce::JSON::parse(file.loadFileAsString());if(auto* o=json.getDynamicObject()){
            const auto token=o->getProperty("token").toString();
            stored.permit=token==current.token&&current.valid?current:verifyPermit(token,product,device,modulus);
            if(stored.permit.valid)stored.seen=juce::int64(o->getProperty("seen"));
        }}
        const auto marker=directory.getChildFile("trial.used");
        const auto token=marker.getSize()<=1200?marker.loadFileAsString().trim():juce::String();
        const auto saved=token==stored.permit.token&&stored.permit.valid?stored.permit:(token==current.token&&current.valid?current:verifyPermit(token,product,device,modulus));
        if(permitFollows(stored.permit,saved)&&newerPermit(saved,stored.permit))stored.permit=saved;
        return stored;
    }
    bool store(const Permit& permit,int64_t seen){
        DiskGuard guard(diskLock);if(!guard.locked)return false;
        const auto stored=readStored();
        if(!permitFollows(stored.permit,permit)||(stored.permit.token!=permit.token&&newerPermit(stored.permit,permit)))return false;
        if(!directory.createDirectory())return false;
        auto o=std::make_unique<juce::DynamicObject>();o->setProperty("token",permit.token);o->setProperty("seen",juce::var(juce::int64(juce::jmax(seen,stored.seen))));
        return write(directory.getChildFile("trial.used"),permit.token)&&write(directory.getChildFile("trial.state"),juce::JSON::toString(juce::var(o.release()),true));
    }
    void syncFromDisk(int64_t ticks,int64_t wall){
        DiskGuard guard(diskLock);if(!guard.locked)return;
        const auto stored=readStored();const auto& permit=stored.permit;
        if(!permitFollows(current,permit))return;
        highWater=juce::jmax(highWater,stored.seen,permit.issued);
        if(current.valid&&(permit.token==current.token||!newerPermit(permit,current)))return;
        current=permit;used.store(true,std::memory_order_release);terminal.store(permit.expired||permit.revoked,std::memory_order_release);
        const auto window=restoreWindow(permit,wall,highWater,ticks);
        clockBlocked.store(window.rollback,std::memory_order_release);leaseDeadline.store(window.lease,std::memory_order_release);endDeadline.store(window.end,std::memory_order_release);
        serverAt=juce::jmax(wall,highWater);serverTicks=saveAt=ticks;nextCheck=ticks;message.clear();
    }
    void load(){syncFromDisk(monotonicMs(),utcSeconds());wanted.store(hasStarted(),std::memory_order_release);}
};
}
