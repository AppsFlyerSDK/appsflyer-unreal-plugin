// AppsFlyer SDK 7 RPC core. Engine-neutral C++17: standard library only, no Unreal headers.

#pragma once

#include "RpcCore/RpcInterfaces.h"

#include <functional>
#include <memory>
#include <thread>

namespace AppsFlyerRpc {

// One background thread that runs jobs in submit order.
// A slow call delays every call queued behind it on the same worker; RpcClient keeps
// network-bound calls on a second worker for that reason.
class RpcSerialWorker final : public IRpcWorker {
public:
    RpcSerialWorker();
    ~RpcSerialWorker() override;

    RpcSerialWorker(const RpcSerialWorker&) = delete;
    RpcSerialWorker& operator=(const RpcSerialWorker&) = delete;

    bool post(std::function<void()> job) override;
    std::size_t shutdown() override;

private:
    struct Queue;
    // Shared with the thread, so the thread stays valid if this object is destroyed
    // from inside a job.
    std::shared_ptr<Queue> queue_;
    std::thread thread_;
};

} // namespace AppsFlyerRpc
