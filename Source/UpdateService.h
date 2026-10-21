#pragma once
#include <JuceHeader.h>
#include <array>
#include <functional>
#include <optional>

struct DuckUpdateTestAccess;
namespace pocket {
namespace updates {
constexpr juce::int64 intervalMs = 21600LL * 1000;
constexpr int responseLimit = 4096;
constexpr const char* accountUrl = "https://rainlinemusic.com/account";

struct Version {
    std::array<unsigned, 3> numbers{};
    static std::optional<Version> parse(const juce::String&);
    bool operator>(const Version& other) const { return numbers > other.numbers; }
};
struct Reply { int status = 0; juce::String body; };
juce::String newerVersion(const Reply&, const juce::String& installed);
juce::String requestUrl(const juce::String& installed, const juce::String& platform);

// Dependency boundary for deterministic/offline regression tests. The shipping
// implementation uses JUCE's OS HTTPS stack, with normal certificate validation.
class Transport {
public:
    virtual ~Transport() = default;
    virtual Reply get(const juce::String&) = 0;
    virtual void cancel() = 0;
};
enum class Action { none, download, later, never };
struct Notice { juce::String version; };
struct EditorState {
    std::atomic<bool> open{true}, eligible{false};
    // Only the service publishes; UI reads immutable data. Never contains a UI
    // pointer or callback. Closing a view cannot leave a dangling callback.
    std::shared_ptr<const Notice> notice;
private:
    friend class Service;
    juce::String id = juce::Uuid().toString();
};

class Service final : private juce::Thread {
public:
    struct Options {
        juce::File stateFile;
        juce::String lockName, installed, platform;
        std::function<juce::int64()> clock;
        std::function<std::unique_ptr<Transport>()> transport;
        int pollMs = 2000;
    };
    Service();
    explicit Service(Options);
    ~Service() override;
    std::shared_ptr<EditorState> addEditor();
    void closeEditor(const std::shared_ptr<EditorState>&);
    void choose(const std::shared_ptr<EditorState>&, Action);
    static std::shared_ptr<const Notice> notice(const std::shared_ptr<EditorState>& e) {
        return std::atomic_load(&e->notice);
    }
private:
    friend struct ::DuckUpdateTestAccess;
    class Request;
    struct DiskState;
    static Options productionOptions();
    static inline std::atomic<bool> suppressProductionForTests{false};
    Options options;
    juce::String owner = juce::Uuid().toString();
    juce::CriticalSection editorsLock;
    std::vector<std::weak_ptr<EditorState>> editors;
    std::vector<std::pair<Action, juce::int64>> actions;
    std::unique_ptr<Request> request;
    juce::String requestToken;
    double requestStarted = 0;
    std::atomic<bool> urgent{true};
    std::atomic<std::uint64_t> actionEpoch{0};
    void wake() { urgent.store(true); notify(); }
    void run() override;
    void cycle();
    void releaseLease();
    std::vector<std::shared_ptr<EditorState>> liveEditors();
    void publish(const std::vector<std::shared_ptr<EditorState>>&, const juce::String& id, const juce::String& version, std::uint64_t epoch);
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Service)
};
} // namespace updates
} // namespace pocket
