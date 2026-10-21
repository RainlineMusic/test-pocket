#include "UpdateService.h"
#include <limits>
#if JUCE_MAC || JUCE_LINUX
 #include <sys/file.h>
 #include <fcntl.h>
 #include <unistd.h>
#endif

namespace pocket::updates {
std::optional<Version> Version::parse(const juce::String& text) {
    if (text.isEmpty() || text.length() > 32) return {};
    Version v;
    int part = 0, digits = 0;
    for (auto c : text) {
        if (c == '.') {
            if (digits == 0 || part == 2) return {};
            ++part; digits = 0;
        } else {
            if (c < '0' || c > '9' || ++digits > 10) return {};
            const auto digit = unsigned(c - '0');
            if (v.numbers[size_t(part)] > (std::numeric_limits<unsigned>::max() - digit) / 10) return {};
            v.numbers[size_t(part)] = v.numbers[size_t(part)] * 10 + digit;
        }
    }
    if (part != 2 || digits == 0) return {};
    return v;
}
namespace {
// JUCE's JSON parser intentionally accepts extensions (single-quoted strings,
// trailing commas, trailing data). Validate strict JSON first, with a bounded
// nesting depth, before interpreting the API envelope.
class StrictJson {
public:
    explicit StrictJson(const juce::String& text) : at(text.toRawUTF8()), end(at + text.getNumBytesAsUTF8()) {}
    bool valid() { const bool ok = value(0); space(); return ok && at == end; }
private:
    const char* at; const char* end;
    void space() { while (at != end && (*at == ' ' || *at == '\n' || *at == '\r' || *at == '\t')) ++at; }
    bool eat(char c) { if (at != end && *at == c) { ++at; return true; } return false; }
    bool digit() const { return at != end && *at >= '0' && *at <= '9'; }
    bool string() {
        if (!eat('"')) return false;
        while (at != end) {
            const auto c = static_cast<unsigned char>(*at++);
            if (c == '"') return true;
            if (c < 0x20) return false;
            if (c == '\\') {
                if (at == end) return false;
                const char escaped = *at++;
                if (escaped == 'u') {
                    unsigned code = 0;
                    for (int i = 0; i < 4; ++i) {
                        if (at == end || !((*at >= '0' && *at <= '9') || (*at >= 'a' && *at <= 'f') || (*at >= 'A' && *at <= 'F'))) return false;
                        const char hex = *at++;
                        code = code * 16 + unsigned(hex <= '9' ? hex - '0' : ((hex | 32) - 'a' + 10));
                    }
                    // JUCE strings are NUL-terminated. Reject an escaped NUL,
                    // rather than validating a silently truncated product/version.
                    if (code == 0) return false;
                } else if (juce::String("\"\\/bfnrt").indexOfChar(escaped) < 0) return false;
            }
        }
        return false;
    }
    bool literal(const char* text) { while (*text) { if (at == end || *at++ != *text++) return false; } return true; }
    bool value(int depth) {
        if (depth > 16) return false;
        space(); if (at == end) return false;
        if (*at == '"') return string();
        if (*at == '{' || *at == '[') {
            const bool object = *at++ == '{'; const char close = object ? '}' : ']';
            space(); if (eat(close)) return true;
            do {
                space();
                if (object) { if (!string()) return false; space(); if (!eat(':')) return false; }
                if (!value(depth + 1)) return false;
                space(); if (eat(close)) return true;
            } while (eat(','));
            return false;
        }
        if (*at == 't') return literal("true");
        if (*at == 'f') return literal("false");
        if (*at == 'n') return literal("null");
        eat('-');
        if (!eat('0')) { if (!digit() || *at == '0') return false; while (digit()) ++at; }
        if (eat('.')) { if (!digit()) return false; while (digit()) ++at; }
        if (eat('e') || eat('E')) { if (!eat('+')) eat('-'); if (!digit()) return false; while (digit()) ++at; }
        return true;
    }
};
}
juce::String newerVersion(const Reply& reply, const juce::String& installed) {
    if (reply.status != 200 || reply.body.getNumBytesAsUTF8() > responseLimit) return {};
    juce::var json;
    if (!StrictJson(reply.body).valid() || juce::JSON::parse(reply.body, json).failed() || !json.isObject()) return {};
    const auto schema = json["schema_version"], product = json["product"], latest = json["latest_version"];
    if (!(schema.isInt() || schema.isInt64()) || juce::int64(schema) != 1 ||
        !product.isString() || product.toString() != "duck-pocket" || !latest.isString()) return {};
    const auto remote = Version::parse(latest.toString()), current = Version::parse(installed);
    return remote && current && *remote > *current ? latest.toString() : juce::String();
}
juce::String requestUrl(const juce::String& installed, const juce::String& platform) {
    if (!Version::parse(installed) || (platform != "macos" && platform != "windows")) return {};
    return "https://rainlinemusic.com/api/v1/plugins/duck-pocket/update?version=" + installed + "&platform=" + platform;
}
namespace {
class HttpsTransport final : public Transport {
public:
    Reply get(const juce::String& url) override {
        auto input = std::make_shared<juce::WebInputStream>(juce::URL(url), false);
        input->withCustomRequestCommand("GET").withConnectionTimeout(3000).withNumRedirectsToFollow(0)
             .withExtraHeaders("Accept: application/json\r\n");
        {
            const juce::ScopedLock guard(mutex);
            if (cancelled) return {};
            stream = input;
        }
        if (!input->connect(nullptr) || input->isError()) return {};
        Reply reply; reply.status = input->getStatusCode();
        if (reply.status != 200 || input->getTotalLength() > responseLimit) { input->cancel(); return reply; }
        // One sentinel byte distinguishes an oversized/chunked response. The
        // accepted payload is at most 4096 bytes; no unbounded read-to-string.
        std::array<char, responseLimit + 1> bytes{};
        int used = 0;
        while (used < int(bytes.size())) {
            const int read = input->read(bytes.data() + used, int(bytes.size()) - used);
            if (read <= 0) break;
            used += read;
        }
        if (used <= responseLimit && !input->isError() && std::memchr(bytes.data(), 0, size_t(used)) == nullptr && juce::CharPointer_UTF8::isValidString(bytes.data(), used))
            reply.body = juce::String::fromUTF8(bytes.data(), used);
        input->cancel();
        return reply;
    }
    void cancel() override {
        std::shared_ptr<juce::WebInputStream> input;
        { const juce::ScopedLock guard(mutex); cancelled = true; input = stream; }
        if (input) input->cancel();
    }
private:
    juce::CriticalSection mutex;
    std::shared_ptr<juce::WebInputStream> stream;
    bool cancelled = false;
};
struct ProcessGuard {
#if JUCE_MAC || JUCE_LINUX
    int descriptor = -1;
    bool entered = false;
    explicit ProcessGuard(const Service::Options& o) {
        // flock is tied to an open file description, unlike POSIX fcntl's
        // process-wide locks. This also serializes separate plug-in modules
        // (e.g. AU and VST3) loaded in the SAME host process.
        if (o.stateFile.getParentDirectory().createDirectory().failed()) return;
        const auto path = o.stateFile.getFullPathName() + ".lock";
        descriptor = ::open(path.toRawUTF8(), O_CREAT | O_RDWR | O_CLOEXEC, 0600);
        entered = descriptor >= 0 && ::flock(descriptor, LOCK_EX | LOCK_NB) == 0;
    }
    ~ProcessGuard() { if (descriptor >= 0) { if (entered) ::flock(descriptor, LOCK_UN); ::close(descriptor); } }
#else
    juce::InterProcessLock lock;
    bool entered;
    explicit ProcessGuard(const Service::Options& o) : lock(o.lockName), entered(lock.enter(0)) {}
    ~ProcessGuard() { if (entered) lock.exit(); }
#endif
};
}

struct Service::DiskState {
    bool disabled = false;
    juce::int64 next = 0, deferred = 0, leaseUntil = 0;
    juce::String latest, token, leaseOwner, leaseEditor;
    static DiskState load(const juce::File& file) {
        DiskState state;
        if (!file.existsAsFile() || file.getSize() > 8192) return state;
        const auto json = juce::JSON::parse(file.loadFileAsString());
        if (!json.isObject() || int(json["schema_version"]) != 1) return state;
        auto timestamp = [&json](const char* key) {
            const auto value = json[key];
            return (value.isInt64() || value.isInt()) ? juce::jmax(juce::int64(0), juce::int64(value)) : juce::int64(0);
        };
        state.disabled = json["disabled"].isBool() && bool(json["disabled"]);
        state.next = timestamp("next_check_ms"); state.deferred = timestamp("deferred_until_ms");
        state.leaseUntil = timestamp("lease_until_ms");
        for (auto pair : { std::make_pair("latest_version", &state.latest), {"request_token", &state.token},
                           {"lease_owner", &state.leaseOwner}, {"lease_editor", &state.leaseEditor} })
            if (json[pair.first].isString()) *pair.second = json[pair.first].toString();
        if (!Version::parse(state.latest)) state.latest.clear();
        return state;
    }
    bool save(const juce::File& file) const {
        auto* obj = new juce::DynamicObject(); juce::var json(obj);
        obj->setProperty("schema_version", 1); obj->setProperty("disabled", disabled);
        obj->setProperty("next_check_ms", next); obj->setProperty("deferred_until_ms", deferred);
        obj->setProperty("latest_version", latest); obj->setProperty("request_token", token);
        obj->setProperty("lease_owner", leaseOwner); obj->setProperty("lease_editor", leaseEditor);
        obj->setProperty("lease_until_ms", leaseUntil);
        // File::replaceWithText uses TemporaryFile + rename, under the same
        // inter-process lock as all readers. No stale PropertiesFile copies.
        return file.getParentDirectory().createDirectory().wasOk() && file.replaceWithText(juce::JSON::toString(json, true));
    }
    void clearLease() { leaseOwner.clear(); leaseEditor.clear(); leaseUntil = 0; }
};
class Service::Request final : private juce::Thread {
public:
    Request(std::unique_ptr<Transport> t, juce::String u) : Thread("Duck update HTTPS"), transport(std::move(t)), url(std::move(u)) { startThread(); }
    ~Request() override { signalThreadShouldExit(); transport->cancel(); stopThread(-1); }
    std::atomic<bool> done{false};
    Reply reply;
private:
    std::unique_ptr<Transport> transport;
    juce::String url;
    void run() override { reply = transport->get(url); done.store(true, std::memory_order_release); }
};
Service::Options Service::productionOptions() {
    Options o;
    juce::PropertiesFile::Options file;
    file.applicationName = "DuckPocket"; file.filenameSuffix = "updates";
    file.folderName = "RainlineMusic"; file.osxLibrarySubFolder = "Application Support";
    o.stateFile = file.getDefaultFile(); o.lockName = "RainlineMusic.DuckPocket.updates.v1";
    o.installed = JucePlugin_VersionString;
#if JUCE_WINDOWS
    o.platform = "windows";
#elif JUCE_MAC
    o.platform = "macos";
#endif
    o.clock = [] { return juce::Time::currentTimeMillis(); };
    o.transport = [] { return std::make_unique<HttpsTransport>(); };
    return o;
}
Service::Service() : Thread("Duck updates"), options(productionOptions()) {
    if (!suppressProductionForTests.load() && requestUrl(options.installed, options.platform).isNotEmpty()) startThread();
}
Service::Service(Options o) : Thread("Duck updates"), options(std::move(o)) {
    jassert(options.clock && options.transport && options.pollMs > 0);
    startThread();
}
Service::~Service() { signalThreadShouldExit(); notify(); stopThread(-1); }
std::shared_ptr<EditorState> Service::addEditor() {
    auto editor = std::make_shared<EditorState>();
    { const juce::ScopedLock guard(editorsLock); editors.push_back(editor); }
    wake(); return editor;
}
void Service::closeEditor(const std::shared_ptr<EditorState>& editor) {
    editor->open.store(false); editor->eligible.store(false); wake();
}
void Service::choose(const std::shared_ptr<EditorState>& editor, Action action) {
    { const juce::ScopedLock guard(editorsLock); actions.emplace_back(action, options.clock()); ++actionEpoch; }
    // Clear the calling UI immediately. Other views are never offered the
    // cached version while a global dismissal is waiting to be committed.
    std::atomic_store(&editor->notice, std::shared_ptr<const Notice>());
    wake();
}
std::vector<std::shared_ptr<EditorState>> Service::liveEditors() {
    const juce::ScopedLock guard(editorsLock);
    std::vector<std::shared_ptr<EditorState>> live;
    for (auto it = editors.begin(); it != editors.end();) {
        if (auto e = it->lock()) { live.push_back(std::move(e)); ++it; } else it = editors.erase(it);
    }
    return live;
}
void Service::publish(const std::vector<std::shared_ptr<EditorState>>& live, const juce::String& id, const juce::String& version, std::uint64_t epoch) {
    const juce::ScopedLock guard(editorsLock);
    const bool current = actionEpoch.load() == epoch;
    for (const auto& e : live) {
        const bool show = current && e->id == id && e->open.load() && e->eligible.load() && version.isNotEmpty();
        const auto old = notice(e);
        if ((show && old && old->version == version) || (!show && !old)) continue;
        std::shared_ptr<const Notice> next;
        if (show) next = std::make_shared<const Notice>(Notice{version});
        std::atomic_store(&e->notice, std::move(next));
    }
}
void Service::run() {
    double nextRead = 0;
    while (!threadShouldExit()) {
        const auto tick = juce::Time::getMillisecondCounterHiRes();
        if (request && !request->done.load(std::memory_order_acquire) && tick - requestStarted >= 6000) {
            request.reset(); requestToken.clear(); // persisted schedule still prevents retries
        }
        const bool complete = request && request->done.load(std::memory_order_acquire);
        if (urgent.exchange(false) || tick >= nextRead || complete) { cycle(); nextRead = tick + options.pollMs; }
        wait(request ? 100 : options.pollMs);
    }
    request.reset(); // cancel + join; no detached code can outlive the plug-in
    // A click followed immediately by closing the last instance must persist.
    // Retry only the short file-lock transaction; never start HTTPS on exit.
    for (int attempts = 0; attempts < 50; ++attempts) {
        { const juce::ScopedLock guard(editorsLock); if (actions.empty()) break; }
        cycle(); juce::Thread::sleep(20);
    }
    releaseLease();
}
void Service::cycle() {
    auto live = liveEditors();
    bool start = false, stop = false;
    juce::String showId, showVersion, newToken;
    std::vector<std::pair<Action, juce::int64>> commands;
    std::uint64_t epoch;
    { const juce::ScopedLock guard(editorsLock); commands = actions; epoch = actionEpoch.load(); }
    {
        ProcessGuard guard(options);
        if (!guard.entered) { publish(live, {}, {}, epoch); return; }
        auto state = DiskState::load(options.stateFile);
        const auto now = options.clock();
        bool changed = false;
        for (const auto& command : commands) {
            if (command.first == Action::never) state.disabled = true;
            if (command.first == Action::later) state.next = state.deferred = command.second + intervalMs;
            state.latest.clear(); state.token.clear(); state.clearLease(); changed = true;
            stop = true;
        }
        if (request && request->done.load(std::memory_order_acquire)) {
            if (!state.disabled && state.token == requestToken && now >= state.deferred) {
                state.latest = newerVersion(request->reply, options.installed);
                state.token.clear(); state.clearLease(); changed = true;
            }
            stop = true;
        }
        if (state.disabled) { stop = true; state.latest.clear(); state.clearLease(); }
        const auto remote = Version::parse(state.latest), local = Version::parse(options.installed);
        const bool available = !state.disabled && now >= state.deferred && remote && local && *remote > *local;
        if (state.leaseOwner == owner) {
            const auto visible = std::find_if(live.begin(), live.end(), [&](const auto& e) {
                return e->id == state.leaseEditor && e->open.load() && e->eligible.load();
            });
            if (!available || visible == live.end()) { state.clearLease(); changed = true; }
            else {
                showId = state.leaseEditor; showVersion = state.latest;
                if (state.leaseUntil < now + 10000) { state.leaseUntil = now + 15000; changed = true; }
            }
        }
        if (available && (state.leaseOwner.isEmpty() || state.leaseUntil <= now)) {
            const auto first = std::find_if(live.begin(), live.end(), [](const auto& e) { return e->open.load() && e->eligible.load(); });
            if (first != live.end()) {
                state.leaseOwner = owner; state.leaseEditor = (*first)->id; state.leaseUntil = now + 15000;
                showId = state.leaseEditor; showVersion = state.latest; changed = true;
            }
        }
        if (!threadShouldExit() && !state.disabled && !request && now >= state.next && now >= state.deferred) {
            // Reserve BEFORE starting HTTPS. A second host observes the saved
            // six-hour schedule even if this process crashes during the request.
            state.next = now + intervalMs; state.token = newToken = juce::Uuid().toString();
            state.latest.clear(); state.clearLease(); showId.clear(); showVersion.clear();
            start = changed = true;
        }
        if (changed && !state.save(options.stateFile)) { publish(live, {}, {}, epoch); return; }
        {
            const juce::ScopedLock editorsGuard(editorsLock);
            actions.erase(actions.begin(), actions.begin() + std::ptrdiff_t(commands.size()));
        }
    }
    publish(live, showId, showVersion, epoch);
    if (stop) { request.reset(); requestToken.clear(); }
    if (start && !threadShouldExit()) {
        requestToken = newToken; requestStarted = juce::Time::getMillisecondCounterHiRes();
        request = std::make_unique<Request>(options.transport(), requestUrl(options.installed, options.platform));
    }
}
void Service::releaseLease() {
    ProcessGuard guard(options);
    if (!guard.entered) return;
    auto state = DiskState::load(options.stateFile);
    if (state.leaseOwner == owner) { state.clearLease(); state.save(options.stateFile); }
}
} // namespace pocket::updates
