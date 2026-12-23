// AppsFlyer SDK 7 RPC core. Engine-neutral C++17: standard library only, no Unreal headers.

#pragma once

#include "RpcCore/RpcTypes.h"

#include <mutex>
#include <vector>

namespace AppsFlyerRpc {

// Result holder for one RPC call. The result is set at most once; completions added
// after that run immediately on the caller's thread.
class RpcTaskState {
public:
    void addCompletion(Completion completion);

    // Returns false (and changes nothing) if a result was already set, for example a late
    // native response after a timeout.
    bool finish(const RpcResult& result);

    bool isDone() const;
    // Valid only when isDone() is true.
    RpcResult result() const;

private:
    mutable std::mutex mutex_;
    bool done_ = false;
    RpcResult result_;
    std::vector<Completion> pending_;
};

} // namespace AppsFlyerRpc
