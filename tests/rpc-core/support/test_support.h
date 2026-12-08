// Test doubles for the headless RPC core tests.

#pragma once

#include "RpcCore/RpcInterfaces.h"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <functional>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace aftest {

// IJsonCodec over nlohmann::json. Integers stay integers; object order is kept.
class NlohmannCodec final : public AppsFlyerRpc::IJsonCodec {
public:
    bool parse(const std::string& text, AppsFlyerRpc::JsonValue& out, std::string& error) const override;
};

// Queues posted work until the test "game thread" (the test's main thread) drains it.
class QueuedPoster final : public AppsFlyerRpc::IGameThreadPoster {
public:
    void post(std::function<void()> work) override;
    // Runs everything queued so far on the calling thread. Returns the number of jobs run.
    std::size_t drain();
    std::size_t pending() const;

private:
    mutable std::mutex mutex_;
    std::deque<std::function<void()>> queue_;
};

// Records requests in order and answers from a script.
class ScriptedTransport final : public AppsFlyerRpc::IRpcTransport {
public:
    struct Reply {
        bool delivered = true;
        std::string response = "{\"success\":true,\"data\":null}";
        AppsFlyerRpc::RpcError error;
        std::chrono::milliseconds delay{0};
        bool throwException = false;
    };
    using Script = std::function<Reply(const std::string& wireMethod, const std::string& requestJson)>;

    explicit ScriptedTransport(AppsFlyerRpc::Platform platform) : platform_(platform) {}

    AppsFlyerRpc::Platform platform() const override { return platform_; }
    bool executeBlocking(const std::string& requestJson, std::string& responseJson,
                         AppsFlyerRpc::RpcError& error) override;
    void setEventSink(std::function<void(const std::string& eventJson)> sink) override;

    // Fixed reply for one wire method (overrides the script).
    void setReply(const std::string& wireMethod, Reply reply);
    void setScript(Script script);
    void emitEvent(const std::string& eventJson);

    std::vector<std::string> requests() const;      // full request JSON, oldest first
    std::vector<std::string> wireMethods() const;   // "method" of each request
    std::vector<std::thread::id> callerThreads() const;

private:
    AppsFlyerRpc::Platform platform_;
    mutable std::mutex mutex_;
    std::map<std::string, Reply> replies_;
    Script script_;
    std::vector<std::string> requests_;
    std::vector<std::string> methods_;
    std::vector<std::thread::id> threads_;
    std::function<void(const std::string&)> sink_;
};

} // namespace aftest
