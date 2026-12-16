// AppsFlyer SDK 7 RPC core. Engine-neutral C++17: standard library only, no Unreal headers.
//
// The engine supplies these four pieces. Unreal adapters live in Private/RpcUnreal;
// headless test doubles live in tests/rpc-core/support.

#pragma once

#include "RpcCore/RpcTypes.h"

#include <functional>
#include <string>

namespace AppsFlyerRpc {

// Synchronous native bridge. executeBlocking is only ever called on the RPC worker.
class IRpcTransport {
public:
    virtual ~IRpcTransport() = default;

    virtual Platform platform() const = 0;

    // Sends one request ({"method":..,"params":{..}}). On success fills responseJson and
    // returns true. On a transport failure returns false and fills error.
    virtual bool executeBlocking(const std::string& requestJson, std::string& responseJson, RpcError& error) = 0;

    // The core installs one sink for inbound rpcEvent JSON. It may be called from any thread.
    virtual void setEventSink(std::function<void(const std::string& eventJson)> sink) = 0;
};

// Runs work on the game thread.
class IGameThreadPoster {
public:
    virtual ~IGameThreadPoster() = default;
    virtual void post(std::function<void()> work) = 0;
};

// Parses JSON text. Must not throw.
class IJsonCodec {
public:
    virtual ~IJsonCodec() = default;
    virtual bool parse(const std::string& text, JsonValue& out, std::string& error) const = 0;
};

// Runs RPC jobs off the game thread. RpcClient uses two serial queues (RpcSerialWorker),
// one for quick calls and one for calls that wait on the network, and starts calls in
// submit order across both: listeners, then setPluginInfo, then init, then start.
class IRpcWorker {
public:
    virtual ~IRpcWorker() = default;
    // Returns false once the worker is shut down; the job is not run.
    virtual bool post(std::function<void()> job) = 0;
    // Stops accepting jobs, finishes the running job, drops the rest and joins.
    // Returns the number of dropped jobs.
    virtual std::size_t shutdown() = 0;
};

} // namespace AppsFlyerRpc
