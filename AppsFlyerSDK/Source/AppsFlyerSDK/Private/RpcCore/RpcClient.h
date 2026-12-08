// AppsFlyer SDK 7 RPC core. Engine-neutral C++17: standard library only, no Unreal headers.

#pragma once

#include "RpcCore/RpcInterfaces.h"
#include "RpcCore/RpcTask.h"
#include "RpcCore/RpcTypes.h"

#include <atomic>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>

namespace AppsFlyerRpc {

struct ClientConfig {
    std::shared_ptr<IRpcTransport> transport;
    std::shared_ptr<IGameThreadPoster> poster;
    std::shared_ptr<IJsonCodec> codec;
    std::shared_ptr<IRpcWorker> worker;  // null: a new RpcSerialWorker
    std::string pluginId;
    std::string pluginVersion;
    // Sent as setPluginInfo additionalParams.engine_version. Optional.
    std::function<std::string()> engineVersionProvider;
    Logger logger;  // optional
};

// Runs schema methods over the injected transport.
//
// - Every call runs on the worker, never on the caller's thread, and completes exactly
//   once on the game thread.
// - setPluginInfo is sent once, right before the first successful init.
// - Listener handlers are kept here; inbound rpcEvent JSON is routed to them on the
//   game thread.
class RpcClient : public std::enable_shared_from_this<RpcClient> {
public:
    static std::shared_ptr<RpcClient> create(ClientConfig config);
    ~RpcClient();

    RpcClient(const RpcClient&) = delete;
    RpcClient& operator=(const RpcClient&) = delete;

    // `publicParams` is an object shaped like the schema's publicApi.parameters.
    // Use registerListener for methods that have callbacks.
    std::shared_ptr<RpcTaskState> execute(const std::string& method, const JsonValue& publicParams,
                                          Completion onComplete = {});

    // Installs the handlers (keyed by public callback name) and sends the register call.
    // If the native register fails, the previous handlers are restored.
    std::shared_ptr<RpcTaskState> registerListener(const std::string& method,
                                                   const std::map<std::string, CallbackHandler>& handlers,
                                                   Completion onComplete = {});

    // Entry point for inbound rpcEvent JSON ({"event": name, "data": payload}). Any thread.
    void onNativeEvent(const std::string& eventJson);

    // Stops the worker. Queued calls that never started, and calls made afterwards,
    // complete with ErrorCode::kShutdown.
    void shutdown();

    Platform platform() const;
    const IJsonCodec& codec() const { return *config_.codec; }

    // Exposed for tests.
    bool hasHandler(const std::string& callbackName) const;
    static bool buildWireParams(const PlatformSpec& spec, const JsonValue& publicParams, JsonValue& wireParams,
                                std::string& error);
    static RpcResult decodeResponse(const std::string& responseJson, ResultKind kind, const IJsonCodec& codec);

private:
    explicit RpcClient(ClientConfig config);

    struct ListenerSlot {
        CallbackHandler handler;
        std::uint64_t generation = 0;
    };

    // A call accepted by the worker that has not started yet.
    struct PendingCall {
        std::shared_ptr<RpcTaskState> task;
        std::function<void(const RpcResult&)> beforeFinish;
    };

    std::shared_ptr<RpcTaskState> makeTask(Completion onComplete);
    void completeOnGameThread(const std::shared_ptr<RpcTaskState>& task, RpcResult result,
                              std::function<void(const RpcResult&)> beforeFinish = {});
    void submit(const MethodSpec& method, JsonValue publicParams, const std::shared_ptr<RpcTaskState>& task,
                std::function<void(const RpcResult&)> beforeFinish);
    // Removes a queued call from pending_. False if shutdown already failed it.
    bool takePending(std::uint64_t id, PendingCall* out = nullptr);
    void failPendingCalls();

    RpcResult runOnWorker(const MethodSpec& method, const JsonValue& publicParams);
    RpcResult callWire(const MethodSpec& method, const JsonValue& publicParams);
    RpcResult sendPluginInfoOnce();
    std::string resolveCallbackName(const std::string& eventName) const;
    void log(LogLevel level, const std::string& message) const;

    ClientConfig config_;
    std::atomic<bool> shutdown_{false};
    bool pluginInfoSent_ = false;  // worker thread only

    mutable std::mutex listenersMutex_;
    std::map<std::string, ListenerSlot> listeners_;
    std::uint64_t nextGeneration_ = 1;

    std::mutex pendingMutex_;
    std::map<std::uint64_t, PendingCall> pending_;
    std::uint64_t nextPendingId_ = 1;
};

} // namespace AppsFlyerRpc
