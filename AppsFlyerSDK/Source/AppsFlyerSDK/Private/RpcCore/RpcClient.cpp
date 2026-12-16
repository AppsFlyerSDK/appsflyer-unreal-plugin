#include "RpcCore/RpcClient.h"

#include "RpcCore/RpcSerialWorker.h"

#include <utility>
#include <vector>

#if defined(__cpp_exceptions) || defined(__EXCEPTIONS) || defined(_CPPUNWIND)
#define AF_RPC_HAS_EXCEPTIONS 1
#else
#define AF_RPC_HAS_EXCEPTIONS 0
#endif

namespace AppsFlyerRpc {

const char* platformName(Platform platform) {
    switch (platform) {
    case Platform::Android:
        return "android";
    case Platform::Ios:
        return "ios";
    default:
        return "unsupported";
    }
}

RpcResult RpcResult::failure(std::string code, std::string message) {
    RpcResult result;
    result.success = false;
    result.hasError = true;
    result.error.code = std::move(code);
    result.error.message = std::move(message);
    return result;
}

const PlatformSpec& platformSpec(const MethodSpec& method, Platform platform) {
    static const PlatformSpec kNone = {nullptr, nullptr, 0};
    switch (platform) {
    case Platform::Android:
        return method.android;
    case Platform::Ios:
        return method.ios;
    default:
        return kNone;
    }
}

namespace {

constexpr const char* kInitMethod = "init";
constexpr const char* kPluginInfoMethod = "setPluginInfo";

std::string errorCodeText(const JsonValue& code) {
    if (code.isString()) {
        return code.asString();
    }
    if (code.isNull()) {
        return {};
    }
    return code.toJson();
}

} // namespace

std::shared_ptr<RpcClient> RpcClient::create(ClientConfig config) {
    if (!config.worker) {
        config.worker = std::make_shared<RpcSerialWorker>();
    }
    if (!config.slowWorker) {
        config.slowWorker = std::make_shared<RpcSerialWorker>();
    }
    std::shared_ptr<RpcClient> client(new RpcClient(std::move(config)));
    std::weak_ptr<RpcClient> weak = client;
    if (client->config_.transport) {
        client->config_.transport->setEventSink([weak](const std::string& eventJson) {
            if (std::shared_ptr<RpcClient> strong = weak.lock()) {
                strong->onNativeEvent(eventJson);
            }
        });
    }
    return client;
}

RpcClient::RpcClient(ClientConfig config) : config_(std::move(config)) {}

RpcClient::~RpcClient() {
    shutdown();
}

void RpcClient::shutdown() {
    if (shutdown_.exchange(true)) {
        return;
    }
    if (config_.transport) {
        config_.transport->setEventSink({});
    }
    {
        // Wake calls waiting for their turn; they return without running.
        std::lock_guard<std::mutex> lock(turnMutex_);
        turnsStopped_ = true;
    }
    turnChanged_.notify_all();
    std::size_t dropped = 0;
    for (const std::shared_ptr<IRpcWorker>& worker : {config_.worker, config_.slowWorker}) {
        if (worker) {
            dropped += worker->shutdown();
        }
    }
    if (dropped > 0) {
        log(LogLevel::Warning, "RPC workers shut down with " + std::to_string(dropped) + " queued call(s) dropped");
    }
    // Both workers are joined, so nothing in pending_ can start any more.
    failPendingCalls();
}

bool RpcClient::takePending(std::uint64_t id, PendingCall* out) {
    std::lock_guard<std::mutex> lock(pendingMutex_);
    const auto it = pending_.find(id);
    if (it == pending_.end()) {
        return false;
    }
    if (out != nullptr) {
        *out = std::move(it->second);
    }
    pending_.erase(it);
    return true;
}

bool RpcClient::waitForTurn(std::uint64_t id, bool slow) {
    std::unique_lock<std::mutex> lock(turnMutex_);
    // Quick calls run one at a time on their lane, so at most one can be running here.
    turnChanged_.wait(lock, [this, id, slow]() {
        return turnsStopped_ || (nextToStart_ == id && !(slow && quickCallRunning_));
    });
    if (turnsStopped_) {
        return false;
    }
    if (!slow) {
        quickCallRunning_ = true;
    }
    advanceTurnLocked();
    lock.unlock();
    turnChanged_.notify_all();
    return true;
}

void RpcClient::endQuickCall() {
    {
        std::lock_guard<std::mutex> lock(turnMutex_);
        quickCallRunning_ = false;
    }
    turnChanged_.notify_all();
}

void RpcClient::abandonTurn(std::uint64_t id) {
    {
        std::lock_guard<std::mutex> lock(turnMutex_);
        if (nextToStart_ == id) {
            advanceTurnLocked();
        } else {
            abandonedTurns_.insert(id);
        }
    }
    turnChanged_.notify_all();
}

void RpcClient::advanceTurnLocked() {
    ++nextToStart_;
    while (abandonedTurns_.erase(nextToStart_) > 0) {
        ++nextToStart_;
    }
}

bool RpcClient::isSlowCall(const MethodSpec& method, const JsonValue& publicParams) {
    const std::string name = method.name;
    if (name == "validateAndLogInAppPurchase") {
        return true;
    }
    const bool awaitDefault = name == "generateInviteLink";
    if (!awaitDefault && name != "start" && name != "logEvent") {
        return false;
    }
    const JsonValue* await = publicParams.find("awaitResponse");
    return await != nullptr && await->isBool() ? await->asBool() : awaitDefault;
}

void RpcClient::failPendingCalls() {
    std::map<std::uint64_t, PendingCall> dropped;
    {
        std::lock_guard<std::mutex> lock(pendingMutex_);
        dropped.swap(pending_);
    }
    for (auto& entry : dropped) {
        completeOnGameThread(entry.second.task,
                             RpcResult::failure(ErrorCode::kShutdown, "AppsFlyer RPC client shut down before the call ran"),
                             std::move(entry.second.beforeFinish));
    }
}

Platform RpcClient::platform() const {
    return config_.transport ? config_.transport->platform() : Platform::Unsupported;
}

void RpcClient::log(LogLevel level, const std::string& message) const {
    if (config_.logger) {
        config_.logger(level, message);
    }
}

bool RpcClient::hasHandler(const std::string& callbackName) const {
    std::lock_guard<std::mutex> lock(listenersMutex_);
    const auto it = listeners_.find(callbackName);
    return it != listeners_.end() && static_cast<bool>(it->second.handler);
}

std::shared_ptr<RpcTaskState> RpcClient::makeTask(Completion onComplete) {
    auto task = std::make_shared<RpcTaskState>();
    task->addCompletion(std::move(onComplete));
    return task;
}

void RpcClient::completeOnGameThread(const std::shared_ptr<RpcTaskState>& task, RpcResult result,
                                     std::function<void(const RpcResult&)> beforeFinish) {
    // weak_from_this: also called from ~RpcClient (via shutdown), where shared_from_this throws.
    std::weak_ptr<RpcClient> weak = weak_from_this();
    config_.poster->post([weak, task, result, beforeFinish]() {
        if (beforeFinish) {
            beforeFinish(result);
        }
        if (!task->finish(result)) {
            if (std::shared_ptr<RpcClient> strong = weak.lock()) {
                strong->log(LogLevel::Warning, "Dropped a late RPC result: the call had already completed");
            }
        }
    });
}

void RpcClient::submit(const MethodSpec& method, JsonValue publicParams, const std::shared_ptr<RpcTaskState>& task,
                       std::function<void(const RpcResult&)> beforeFinish) {
    if (shutdown_.load()) {
        completeOnGameThread(task, RpcResult::failure(ErrorCode::kShutdown, "AppsFlyer RPC client is shut down"),
                             std::move(beforeFinish));
        return;
    }
    std::weak_ptr<RpcClient> weak = shared_from_this();
    const MethodSpec* spec = &method;  // points into the static method table
    const bool slow = isSlowCall(method, publicParams);
    const std::shared_ptr<IRpcWorker>& lane = slow ? config_.slowWorker : config_.worker;

    std::lock_guard<std::mutex> submitLock(submitMutex_);
    std::uint64_t id = 0;
    {
        std::lock_guard<std::mutex> lock(pendingMutex_);
        id = nextPendingId_++;
        pending_[id] = PendingCall{task, beforeFinish};
    }
    const bool accepted = lane->post([weak, id, spec, publicParams, slow]() {
        std::shared_ptr<RpcClient> strong = weak.lock();
        if (!strong) {
            return;
        }
        if (!strong->waitForTurn(id, slow)) {
            return;  // shut down while waiting; shutdown fails the call
        }
        PendingCall call;
        if (strong->takePending(id, &call)) {  // false: already failed by shutdown
            RpcResult result = strong->runOnWorker(*spec, publicParams);
            strong->completeOnGameThread(call.task, std::move(result), std::move(call.beforeFinish));
        }
        if (!slow) {
            strong->endQuickCall();
        }
    });
    if (!accepted) {
        abandonTurn(id);
        if (takePending(id)) {
            completeOnGameThread(task, RpcResult::failure(ErrorCode::kShutdown, "AppsFlyer RPC worker is shut down"),
                                 std::move(beforeFinish));
        }
    }
}

std::shared_ptr<RpcTaskState> RpcClient::execute(const std::string& method, const JsonValue& publicParams,
                                                 Completion onComplete) {
    std::shared_ptr<RpcTaskState> task = makeTask(std::move(onComplete));
    const MethodSpec* spec = findMethodSpec(method);
    if (spec == nullptr) {
        completeOnGameThread(task, RpcResult::failure(ErrorCode::kUnknownMethod, "Unknown RPC method: " + method));
        return task;
    }
    if (spec->callbackCount > 0) {
        completeOnGameThread(task, RpcResult::failure(ErrorCode::kInvalidParams,
                                                      method + " has callbacks; use registerListener"));
        return task;
    }
    if (spec->unregisters != nullptr) {
        // Clear local handlers right away, even when the native side has no unregister call.
        if (const MethodSpec* registerSpec = findMethodSpec(spec->unregisters)) {
            std::lock_guard<std::mutex> lock(listenersMutex_);
            for (std::size_t i = 0; i < registerSpec->callbackCount; ++i) {
                listeners_.erase(registerSpec->callbacks[i].name);
            }
        }
    }
    submit(*spec, publicParams.isObject() ? publicParams : JsonValue::object(), task, {});
    return task;
}

std::shared_ptr<RpcTaskState> RpcClient::registerListener(const std::string& method,
                                                          const std::map<std::string, CallbackHandler>& handlers,
                                                          Completion onComplete) {
    std::shared_ptr<RpcTaskState> task = makeTask(std::move(onComplete));
    const MethodSpec* spec = findMethodSpec(method);
    if (spec == nullptr || spec->callbackCount == 0) {
        completeOnGameThread(task, RpcResult::failure(ErrorCode::kUnknownMethod, "Not a listener method: " + method));
        return task;
    }

    // Snapshot the previous handlers, then install the new ones before the native call so
    // that an event sent right after native registration is not lost.
    std::map<std::string, ListenerSlot> previous;
    std::uint64_t generation = 0;
    {
        std::lock_guard<std::mutex> lock(listenersMutex_);
        generation = nextGeneration_++;
        for (std::size_t i = 0; i < spec->callbackCount; ++i) {
            const std::string name = spec->callbacks[i].name;
            const auto existing = listeners_.find(name);
            if (existing != listeners_.end()) {
                previous[name] = existing->second;
            }
            const auto handler = handlers.find(name);
            ListenerSlot slot;
            slot.generation = generation;
            if (handler != handlers.end()) {
                slot.handler = handler->second;
            }
            listeners_[name] = slot;
        }
    }

    std::weak_ptr<RpcClient> weak = shared_from_this();
    const MethodSpec* registerSpec = spec;
    auto rollbackOnFailure = [weak, registerSpec, previous, generation](const RpcResult& result) {
        if (result.success) {
            return;
        }
        std::shared_ptr<RpcClient> strong = weak.lock();
        if (!strong) {
            return;
        }
        std::lock_guard<std::mutex> lock(strong->listenersMutex_);
        for (std::size_t i = 0; i < registerSpec->callbackCount; ++i) {
            const std::string name = registerSpec->callbacks[i].name;
            const auto current = strong->listeners_.find(name);
            if (current == strong->listeners_.end() || current->second.generation != generation) {
                continue;  // replaced by a later registration or cleared by unregister
            }
            const auto before = previous.find(name);
            if (before != previous.end()) {
                current->second = before->second;
            } else {
                strong->listeners_.erase(current);
            }
        }
    };

    submit(*spec, JsonValue::object(), task, rollbackOnFailure);
    return task;
}

RpcResult RpcClient::runOnWorker(const MethodSpec& method, const JsonValue& publicParams) {
    const Platform current = platform();
    const PlatformSpec& wire = platformSpec(method, current);
    if (wire.wireMethod == nullptr) {
        if (method.unregisters != nullptr) {
            RpcResult localOnly;
            localOnly.success = true;
            return localOnly;
        }
        return RpcResult::failure(ErrorCode::kUnsupportedPlatform,
                                  std::string(method.name) + " is not available on " + platformName(current));
    }

    if (std::string(method.name) == kInitMethod) {
        RpcResult pluginInfo = sendPluginInfoOnce();
        if (!pluginInfo.success) {
            return pluginInfo;
        }
    }
    return callWire(method, publicParams);
}

RpcResult RpcClient::sendPluginInfoOnce() {
    RpcResult ok;
    ok.success = true;
    if (pluginInfoSent_) {
        return ok;
    }
    const MethodSpec* spec = findMethodSpec(kPluginInfoMethod);
    if (spec == nullptr || platformSpec(*spec, platform()).wireMethod == nullptr) {
        log(LogLevel::Warning, "setPluginInfo is not in the method table; skipped");
        pluginInfoSent_ = true;
        return ok;
    }

    JsonValue params = JsonValue::object();
    params.set("plugin", JsonValue::fromString(config_.pluginId));
    params.set("pluginVersion", JsonValue::fromString(config_.pluginVersion));
    JsonValue additional = JsonValue::object();
    if (config_.engineVersionProvider) {
        additional.set("engine_version", JsonValue::fromString(config_.engineVersionProvider()));
    }
    params.set("additionalParams", additional);

    RpcResult result = callWire(*spec, params);
    if (result.success) {
        pluginInfoSent_ = true;
    }
    return result;
}

RpcResult RpcClient::callWire(const MethodSpec& method, const JsonValue& publicParams) {
    const PlatformSpec& wire = platformSpec(method, platform());

    JsonValue wireParams;
    std::string buildError;
    if (!buildWireParams(wire, publicParams, wireParams, buildError)) {
        return RpcResult::failure(ErrorCode::kInvalidParams, std::string(method.name) + ": " + buildError);
    }

    JsonValue request = JsonValue::object();
    request.set("method", JsonValue::fromString(wire.wireMethod));
    request.set("params", wireParams);
    const std::string requestJson = request.toJson();
    // Method name only: params can carry the dev key and personal data.
    log(LogLevel::Verbose, "RPC request: " + std::string(wire.wireMethod));

    std::string responseJson;
    RpcError transportError;
    bool delivered = false;
#if AF_RPC_HAS_EXCEPTIONS
    try {
        delivered = config_.transport->executeBlocking(requestJson, responseJson, transportError);
    } catch (const std::exception& ex) {
        return RpcResult::failure(ErrorCode::kTransportError, std::string("Transport threw: ") + ex.what());
    } catch (...) {
        return RpcResult::failure(ErrorCode::kTransportError, "Transport threw an unknown exception");
    }
#else
    delivered = config_.transport->executeBlocking(requestJson, responseJson, transportError);
#endif
    if (!delivered) {
        return RpcResult::failure(transportError.code.empty() ? ErrorCode::kTransportError : transportError.code,
                                  transportError.message);
    }
    log(LogLevel::Verbose, "RPC response: " + std::string(wire.wireMethod) + " (" +
                               std::to_string(responseJson.size()) + " bytes)");
    return decodeResponse(responseJson, method.result, *config_.codec);
}

bool RpcClient::buildWireParams(const PlatformSpec& spec, const JsonValue& publicParams, JsonValue& wireParams,
                                std::string& error) {
    wireParams = JsonValue::object();
    for (std::size_t i = 0; i < spec.mappingCount; ++i) {
        const MappingEntry& entry = spec.mappings[i];
        const JsonValue* source = publicParams.find(entry.from);
        if (source != nullptr && entry.path != nullptr) {
            source = resolvePointer(*source, entry.path);
        }
        if (source == nullptr) {
            continue;  // optional field left unset
        }
        JsonValue value = *source;
        if (entry.valueMap != nullptr && value.isString()) {
            bool mapped = false;
            for (std::size_t m = 0; m < entry.valueMapSize; ++m) {
                if (value.asString() == entry.valueMap[m].key) {
                    value = JsonValue::fromString(entry.valueMap[m].value);
                    mapped = true;
                    break;
                }
            }
            if (!mapped) {
                error = "no wire value for \"" + value.asString() + "\" in " + entry.from;
                return false;
            }
        }
        if (!setAtPointer(wireParams, entry.target, std::move(value))) {
            error = std::string("cannot write wire field ") + entry.target;
            return false;
        }
    }
    return true;
}

RpcResult RpcClient::decodeResponse(const std::string& responseJson, ResultKind kind, const IJsonCodec& codec) {
    if (responseJson.empty()) {
        return RpcResult::failure(ErrorCode::kInvalidResponse, "Empty RPC response");
    }
    JsonValue root;
    std::string parseError;
    if (!codec.parse(responseJson, root, parseError) || !root.isObject()) {
        return RpcResult::failure(ErrorCode::kInvalidResponse, "Malformed RPC response: " + parseError);
    }
    const JsonValue* success = root.find("success");
    if (success == nullptr || !success->isBool()) {
        return RpcResult::failure(ErrorCode::kInvalidResponse, "RPC response has no boolean \"success\"");
    }

    const JsonValue* data = root.find("data");
    if (!success->asBool()) {
        RpcResult failed = RpcResult::failure(ErrorCode::kNativeError, {});
        if (const JsonValue* error = root.find("error")) {
            if (error->isObject()) {
                if (const JsonValue* code = error->find("code")) {
                    const std::string text = errorCodeText(*code);
                    if (!text.empty()) {
                        failed.error.code = text;
                    }
                }
                if (const JsonValue* message = error->find("message")) {
                    failed.error.message = message->isString() ? message->asString() : message->toJson();
                }
            } else if (error->isString()) {
                failed.error.message = error->asString();
            }
        }
        if (data != nullptr) {
            failed.data = *data;
            failed.dataJson = data->toJson();
        }
        return failed;
    }

    RpcResult result;
    result.success = true;
    if (data != nullptr) {
        result.data = *data;
    }
    result.dataJson = result.data.toJson();

    auto mismatch = [&result](const char* expected) {
        RpcResult bad = RpcResult::failure(ErrorCode::kInvalidResult,
                                           std::string("Expected ") + expected + " result, got " + result.dataJson);
        bad.data = result.data;
        bad.dataJson = result.dataJson;
        return bad;
    };

    switch (kind) {
    case ResultKind::String:
        if (!result.data.isString()) {
            return mismatch("string");
        }
        result.hasValue = true;
        result.stringValue = result.data.asString();
        break;
    case ResultKind::NullableString:
        if (result.data.isString()) {
            result.hasValue = true;
            result.stringValue = result.data.asString();
        } else if (!result.data.isNull()) {
            return mismatch("string or null");
        }
        break;
    case ResultKind::Boolean:
        if (!result.data.isBool()) {
            return mismatch("boolean");
        }
        result.hasValue = true;
        result.boolValue = result.data.asBool();
        break;
    default:
        break;
    }
    return result;
}

std::string RpcClient::resolveCallbackName(const std::string& eventName) const {
    std::size_t count = 0;
    const MethodSpec* methods = methodSpecs(count);
    const Platform current = platform();
    // Exact match for the current platform first, then any platform, then the public name.
    for (int pass = 0; pass < 3; ++pass) {
        for (std::size_t m = 0; m < count; ++m) {
            for (std::size_t c = 0; c < methods[m].callbackCount; ++c) {
                const CallbackSpec& callback = methods[m].callbacks[c];
                const char* candidates[2] = {nullptr, nullptr};
                if (pass == 0) {
                    candidates[0] = current == Platform::Android ? callback.androidEvent
                                    : current == Platform::Ios   ? callback.iosEvent
                                                                 : nullptr;
                } else if (pass == 1) {
                    candidates[0] = callback.androidEvent;
                    candidates[1] = callback.iosEvent;
                } else {
                    candidates[0] = callback.name;
                }
                for (const char* candidate : candidates) {
                    if (candidate != nullptr && eventName == candidate) {
                        return callback.name;
                    }
                }
            }
        }
    }
    return {};
}

void RpcClient::onNativeEvent(const std::string& eventJson) {
    if (shutdown_.load()) {
        return;
    }
    JsonValue root;
    std::string parseError;
    if (!config_.codec->parse(eventJson, root, parseError) || !root.isObject()) {
        log(LogLevel::Warning, "Dropped malformed rpcEvent: " + parseError);
        return;
    }
    const JsonValue* event = root.find("event");
    if (event == nullptr || !event->isString()) {
        log(LogLevel::Warning, "Dropped rpcEvent without an event name");
        return;
    }
    const std::string callbackName = resolveCallbackName(event->asString());
    if (callbackName.empty()) {
        log(LogLevel::Warning, "Dropped unknown rpcEvent: " + event->asString());
        return;
    }
    const JsonValue* data = root.find("data");
    const JsonValue payload = data != nullptr ? *data : JsonValue::null();

    std::weak_ptr<RpcClient> weak = shared_from_this();
    config_.poster->post([weak, callbackName, payload]() {
        std::shared_ptr<RpcClient> strong = weak.lock();
        // Also drop events that were queued for the game thread just before shutdown.
        if (!strong || strong->shutdown_.load()) {
            return;
        }
        CallbackHandler handler;
        {
            std::lock_guard<std::mutex> lock(strong->listenersMutex_);
            const auto it = strong->listeners_.find(callbackName);
            if (it != strong->listeners_.end()) {
                handler = it->second.handler;
            }
        }
        if (handler) {
            handler(payload);
        } else {
            strong->log(LogLevel::Verbose, "No handler for " + callbackName + "; event dropped");
        }
    });
}

} // namespace AppsFlyerRpc
