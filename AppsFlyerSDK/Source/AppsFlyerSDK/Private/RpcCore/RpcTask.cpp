#include "RpcCore/RpcTask.h"

#include <utility>

namespace AppsFlyerRpc {

void RpcTaskState::addCompletion(Completion completion) {
    if (!completion) {
        return;
    }
    RpcResult snapshot;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!done_) {
            pending_.push_back(std::move(completion));
            return;
        }
        snapshot = result_;
    }
    completion(snapshot);
}

bool RpcTaskState::finish(const RpcResult& result) {
    std::vector<Completion> callbacks;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (done_) {
            return false;
        }
        done_ = true;
        result_ = result;
        callbacks.swap(pending_);
    }
    for (Completion& callback : callbacks) {
        callback(result);
    }
    return true;
}

bool RpcTaskState::isDone() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return done_;
}

RpcResult RpcTaskState::result() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return result_;
}

} // namespace AppsFlyerRpc
