#include "support/test_support.h"

#include <nlohmann/json.hpp>

#include <stdexcept>

namespace aftest {

namespace {

AppsFlyerRpc::JsonValue fromNlohmann(const nlohmann::ordered_json& in) {
    using AppsFlyerRpc::JsonValue;
    switch (in.type()) {
    case nlohmann::ordered_json::value_t::boolean:
        return JsonValue::fromBool(in.get<bool>());
    case nlohmann::ordered_json::value_t::number_integer:
        return JsonValue::fromInt(in.get<int64_t>());
    case nlohmann::ordered_json::value_t::number_unsigned:
        return JsonValue::fromInt(static_cast<int64_t>(in.get<uint64_t>()));
    case nlohmann::ordered_json::value_t::number_float:
        return JsonValue::fromDouble(in.get<double>());
    case nlohmann::ordered_json::value_t::string:
        return JsonValue::fromString(in.get<std::string>());
    case nlohmann::ordered_json::value_t::array: {
        JsonValue out = JsonValue::array();
        for (const auto& item : in) {
            out.push(fromNlohmann(item));
        }
        return out;
    }
    case nlohmann::ordered_json::value_t::object: {
        JsonValue out = JsonValue::object();
        for (auto it = in.begin(); it != in.end(); ++it) {
            out.set(it.key(), fromNlohmann(it.value()));
        }
        return out;
    }
    default:
        return JsonValue::null();
    }
}

} // namespace

bool NlohmannCodec::parse(const std::string& text, AppsFlyerRpc::JsonValue& out, std::string& error) const {
    nlohmann::ordered_json parsed = nlohmann::ordered_json::parse(text, nullptr, false);
    if (parsed.is_discarded()) {
        error = "invalid JSON";
        return false;
    }
    out = fromNlohmann(parsed);
    return true;
}

void QueuedPoster::post(std::function<void()> work) {
    std::lock_guard<std::mutex> lock(mutex_);
    queue_.push_back(std::move(work));
}

std::size_t QueuedPoster::drain() {
    std::size_t count = 0;
    for (;;) {
        std::function<void()> job;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (queue_.empty()) {
                return count;
            }
            job = std::move(queue_.front());
            queue_.pop_front();
        }
        job();
        ++count;
    }
}

std::size_t QueuedPoster::pending() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return queue_.size();
}

bool ScriptedTransport::executeBlocking(const std::string& requestJson, std::string& responseJson,
                                        AppsFlyerRpc::RpcError& error) {
    const nlohmann::ordered_json request = nlohmann::ordered_json::parse(requestJson, nullptr, false);
    const std::string method = request.is_object() ? request.value("method", "") : "";

    Reply reply;
    Script script;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        requests_.push_back(requestJson);
        methods_.push_back(method);
        threads_.push_back(std::this_thread::get_id());
        const auto fixed = replies_.find(method);
        if (fixed != replies_.end()) {
            reply = fixed->second;
        } else {
            script = script_;
        }
    }
    if (script) {
        reply = script(method, requestJson);
    }
    if (reply.delay.count() > 0) {
        std::this_thread::sleep_for(reply.delay);
    }
    if (reply.throwException) {
        throw std::runtime_error("scripted transport failure");
    }
    if (!reply.delivered) {
        error = reply.error;
        return false;
    }
    responseJson = reply.response;
    return true;
}

void ScriptedTransport::setEventSink(std::function<void(const std::string& eventJson)> sink) {
    std::lock_guard<std::mutex> lock(mutex_);
    sink_ = std::move(sink);
}

void ScriptedTransport::setReply(const std::string& wireMethod, Reply reply) {
    std::lock_guard<std::mutex> lock(mutex_);
    replies_[wireMethod] = std::move(reply);
}

void ScriptedTransport::setScript(Script script) {
    std::lock_guard<std::mutex> lock(mutex_);
    script_ = std::move(script);
}

void ScriptedTransport::emitEvent(const std::string& eventJson) {
    std::function<void(const std::string&)> sink;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        sink = sink_;
    }
    if (sink) {
        sink(eventJson);
    }
}

std::vector<std::string> ScriptedTransport::requests() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return requests_;
}

std::vector<std::string> ScriptedTransport::wireMethods() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return methods_;
}

std::vector<std::thread::id> ScriptedTransport::callerThreads() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return threads_;
}

} // namespace aftest
