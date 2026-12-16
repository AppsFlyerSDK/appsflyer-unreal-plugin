#include "RpcCore/RpcSerialWorker.h"

#include <condition_variable>
#include <deque>
#include <mutex>
#include <utility>

namespace AppsFlyerRpc {

struct RpcSerialWorker::Queue {
    std::mutex mutex;
    std::condition_variable wake;
    std::deque<std::function<void()>> jobs;
    bool stopping = false;

    void run() {
        while (true) {
            std::function<void()> job;
            {
                std::unique_lock<std::mutex> lock(mutex);
                wake.wait(lock, [this]() { return stopping || !jobs.empty(); });
                if (stopping) {
                    return;
                }
                job = std::move(jobs.front());
                jobs.pop_front();
            }
            job();
        }
    }
};

RpcSerialWorker::RpcSerialWorker() : queue_(std::make_shared<Queue>()) {
    std::shared_ptr<Queue> queue = queue_;
    thread_ = std::thread([queue]() { queue->run(); });
}

RpcSerialWorker::~RpcSerialWorker() {
    shutdown();
    if (thread_.joinable()) {
        // Only reachable when destroyed from inside a job; the thread owns the queue.
        thread_.detach();
    }
}

bool RpcSerialWorker::post(std::function<void()> job) {
    if (!job) {
        return false;
    }
    {
        std::lock_guard<std::mutex> lock(queue_->mutex);
        if (queue_->stopping) {
            return false;
        }
        queue_->jobs.push_back(std::move(job));
    }
    queue_->wake.notify_one();
    return true;
}

std::size_t RpcSerialWorker::shutdown() {
    std::size_t dropped = 0;
    {
        std::lock_guard<std::mutex> lock(queue_->mutex);
        queue_->stopping = true;
        dropped = queue_->jobs.size();
        queue_->jobs.clear();
    }
    queue_->wake.notify_all();
    if (thread_.joinable() && std::this_thread::get_id() != thread_.get_id()) {
        thread_.join();
    }
    return dropped;
}

} // namespace AppsFlyerRpc
