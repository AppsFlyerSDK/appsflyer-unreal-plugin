// AppsFlyer SDK 7 RPC core. Engine-neutral C++17: standard library only, no Unreal headers.

#pragma once

#include "RpcCore/RpcInterfaces.h"
#include "RpcCore/RpcTask.h"
#include "RpcCore/RpcTypes.h"

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <string>

namespace AppsFlyerRpc {

struct ClientConfig {
    std::shared_ptr<IRpcTransport> transport;
    std::shared_ptr<IGameThreadPoster> poster;
    std::shared_ptr<IJsonCodec> codec;
    std::shared_ptr<IRpcWorker> worker;      // fast lane. null: a new RpcSerialWorker
    std::shared_ptr<IRpcWorker> slowWorker;  // slow lane (see isSlowCall). null: a new RpcSerialWorker
    std::string pluginId;
    std::string pluginVersion;
    // Sent as setPluginInfo additionalParams.engine_version. Optional.
    std::function<std::string()> engineVersionProvider;
    Logger logger;  // optional
};

// Runs schema methods over the injected transport.
//
// - Every call runs on a worker, never on the caller's thread, and completes exactly
//   once on the game thread.
// - Two lanes: calls that wait on the network (isSlowCall) run on slowWorker, the rest
//   on worker, so a quick getter is not stuck behind a purchase validation. Calls take
//   their turn in submit order across both lanes, and a slow call starts only after every
//   earlier call has finished (init before start). So the only overlap is a slow call's
//   wait with quick calls submitted after it. Two limits follow: a quick call submitted
//   right after a slow one can reach the native SDK a moment before it (both lanes enter
//   the transport in parallel), and a call queued behind two slow calls still waits for
//   the first of them to finish.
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

    // Stops both workers. Queued calls that never started, and calls made afterwards,
    // complete with ErrorCode::kShutdown.
    void shutdown();

    Platform platform() const;
    const IJsonCodec& codec() const { return *config_.codec; }

    // True for calls that wait on a network response: validateAndLogInAppPurchase,
    // start and logEvent with awaitResponse true, generateInviteLink unless awaitResponse
    // is false. Matches isBlockingRpc in the Android plugin bridge. init is not slow: it
    // must finish before start begins.
    static bool isSlowCall(const MethodSpec& method, const JsonValue& publicParams);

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
    // Start-order gate. False if the client shut down while the call waited.
    // After a true return for a quick call, call endQuickCall once it has run.
    bool waitForTurn(std::uint64_t id, bool slow);
    void endQuickCall();
    void abandonTurn(std::uint64_t id);
    void advanceTurnLocked();

    RpcResult runOnWorker(const MethodSpec& method, const JsonValue& publicParams);
    RpcResult callWire(const MethodSpec& method, const JsonValue& publicParams);
    RpcResult sendPluginInfoOnce();
    std::string resolveCallbackName(const std::string& eventName) const;
    void log(LogLevel level, const std::string& message) const;

    ClientConfig config_;
    std::atomic<bool> shutdown_{false};
    bool pluginInfoSent_ = false;  // fast-lane worker only (init never runs on the slow lane)

    mutable std::mutex listenersMutex_;
    std::map<std::string, ListenerSlot> listeners_;
    std::uint64_t nextGeneration_ = 1;

    std::mutex pendingMutex_;
    std::map<std::uint64_t, PendingCall> pending_;
    std::uint64_t nextPendingId_ = 1;  // also the call's start ticket

    // Held while an id is issued and posted, so each lane receives ids in order.
    std::mutex submitMutex_;

    std::mutex turnMutex_;
    std::condition_variable turnChanged_;
    std::uint64_t nextToStart_ = 1;
    std::set<std::uint64_t> abandonedTurns_;  // ids that will never run (post refused)
    bool quickCallRunning_ = false;
    bool turnsStopped_ = false;
};

} // namespace AppsFlyerRpc
