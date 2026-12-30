// Headless tests for the engine-neutral RPC core (Private/RpcCore) and the generated
// method table. IDs refer to internal-docs/sdk7-rpc-migration/phase-1-test-plan.md (T-CORE).

#include "RpcCore/RpcClient.h"
#include "RpcCore/RpcDeepLink.h"
#include "RpcCore/RpcSerialWorker.h"
#include "RpcCore/RpcTask.h"
#include "support/test_support.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <functional>
#include <iostream>
#include <limits>
#include <memory>
#include <string>
#include <thread>
#include <vector>

using namespace AppsFlyerRpc;
using aftest::NlohmannCodec;
using aftest::QueuedPoster;
using aftest::ScriptedTransport;
using Json = nlohmann::ordered_json;

namespace {

int gFailures = 0;
int gChecks = 0;
const char* gCurrentTest = "";

#define CHECK(cond)                                                                                  \
    do {                                                                                             \
        ++gChecks;                                                                                   \
        if (!(cond)) {                                                                               \
            ++gFailures;                                                                             \
            std::cerr << "  FAIL [" << gCurrentTest << "] " << __FILE__ << ":" << __LINE__ << ": " #cond \
                      << "\n";                                                                       \
        }                                                                                            \
    } while (0)

#define CHECK_EQ(a, b)                                                                               \
    do {                                                                                             \
        ++gChecks;                                                                                   \
        const auto& va_ = (a);                                                                       \
        const auto& vb_ = (b);                                                                       \
        if (!(va_ == vb_)) {                                                                         \
            ++gFailures;                                                                             \
            std::cerr << "  FAIL [" << gCurrentTest << "] " << __FILE__ << ":" << __LINE__ << ": " #a \
                      << " == " #b << "\n    left:  " << va_ << "\n    right: " << vb_ << "\n";      \
        }                                                                                            \
    } while (0)

struct TestCase {
    const char* id;
    const char* name;
    std::function<void()> body;
};

std::vector<TestCase>& registry() {
    static std::vector<TestCase> tests;
    return tests;
}

struct Registrar {
    Registrar(const char* id, const char* name, std::function<void()> body) {
        registry().push_back({id, name, std::move(body)});
    }
};

#define AF_CONCAT2(a, b) a##b
#define AF_CONCAT(a, b) AF_CONCAT2(a, b)
#define TEST(id, name)                                                                     \
    static void AF_CONCAT(test_, __LINE__)();                                              \
    static const Registrar AF_CONCAT(reg_, __LINE__)(id, name, &AF_CONCAT(test_, __LINE__)); \
    static void AF_CONCAT(test_, __LINE__)()

// A client wired to test doubles. The test's thread plays the game thread.
struct Harness {
    explicit Harness(Platform platform = Platform::Android, std::shared_ptr<IRpcWorker> worker = nullptr)
        : transport(std::make_shared<ScriptedTransport>(platform)),
          poster(std::make_shared<QueuedPoster>()),
          codec(std::make_shared<NlohmannCodec>()) {
        ClientConfig config;
        config.transport = transport;
        config.poster = poster;
        config.codec = codec;
        config.worker = std::move(worker);
        config.pluginId = "unreal";
        config.pluginVersion = "7.0.0";
        config.engineVersionProvider = [] { return std::string("5.7.1"); };
        config.logger = [this](LogLevel level, const std::string& message) {
            std::lock_guard<std::mutex> lock(logMutex);
            logs.emplace_back(level, message);
        };
        client = RpcClient::create(std::move(config));
    }

    ~Harness() {
        client->shutdown();
        poster->drain();
    }

    // Drains the poster until `done` holds or the timeout passes.
    bool pumpUntil(const std::function<bool()>& done, std::chrono::milliseconds timeout = std::chrono::seconds(5)) {
        const auto deadline = std::chrono::steady_clock::now() + timeout;
        while (std::chrono::steady_clock::now() < deadline) {
            poster->drain();
            if (done()) {
                return true;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        poster->drain();
        return done();
    }

    // Runs one call to completion and returns its result.
    RpcResult run(const std::string& method, const JsonValue& params = JsonValue::object()) {
        bool done = false;
        RpcResult out;
        client->execute(method, params, [&](const RpcResult& r) {
            out = r;
            done = true;
        });
        CHECK(pumpUntil([&] { return done; }));
        return out;
    }

    RpcResult registerAndWait(const std::string& method, const std::map<std::string, CallbackHandler>& handlers) {
        bool done = false;
        RpcResult out;
        client->registerListener(method, handlers, [&](const RpcResult& r) {
            out = r;
            done = true;
        });
        CHECK(pumpUntil([&] { return done; }));
        return out;
    }

    Json lastRequest() const {
        const auto all = transport->requests();
        return all.empty() ? Json() : Json::parse(all.back());
    }

    bool logged(LogLevel level, const std::string& fragment) {
        std::lock_guard<std::mutex> lock(logMutex);
        return std::any_of(logs.begin(), logs.end(), [&](const std::pair<LogLevel, std::string>& entry) {
            return entry.first == level && entry.second.find(fragment) != std::string::npos;
        });
    }

    std::shared_ptr<ScriptedTransport> transport;
    std::shared_ptr<QueuedPoster> poster;
    std::shared_ptr<NlohmannCodec> codec;
    std::shared_ptr<RpcClient> client;
    std::mutex logMutex;
    std::vector<std::pair<LogLevel, std::string>> logs;
};

JsonValue parse(const std::string& text) {
    JsonValue out;
    std::string error;
    NlohmannCodec codec;
    if (!codec.parse(text, out, error)) {
        std::cerr << "test JSON did not parse: " << text << "\n";
    }
    return out;
}

ScriptedTransport::Reply respond(const std::string& json) {
    ScriptedTransport::Reply reply;
    reply.response = json;
    return reply;
}

} // namespace

// ---------------------------------------------------------------------------
// Ported from the Cocos tests/af-task suite
// ---------------------------------------------------------------------------

TEST("T-CORE-01", "Task completes on the game thread") {
    Harness h;
    h.transport->setReply("stop", respond("{\"success\":true,\"data\":null}"));
    bool done = false;
    std::thread::id completionThread;
    h.client->execute("stop", parse("{\"isStopped\":true}"), [&](const RpcResult&) {
        completionThread = std::this_thread::get_id();
        done = true;
    });
    // Nothing completes until the game thread drains the poster.
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    CHECK(!done);
    CHECK(h.pumpUntil([&] { return done; }));
    CHECK(completionThread == std::this_thread::get_id());
    const auto callers = h.transport->callerThreads();
    CHECK_EQ(callers.size(), 1u);
    CHECK(!callers.empty() && callers[0] != std::this_thread::get_id());
}

TEST("T-CORE-02", "Deep-link register is rolled back when native register fails") {
    Harness h;
    h.transport->setReply("subscribeForDeepLink",
                          respond("{\"success\":false,\"error\":{\"code\":\"E1\",\"message\":\"no\"}}"));
    const RpcResult result = h.registerAndWait("registerDeepLinkListener", {{"onDeepLinking", [](const JsonValue&) {}}});
    CHECK(!result.success);
    CHECK_EQ(result.error.code, std::string("E1"));
    CHECK(!h.client->hasHandler("onDeepLinking"));

    // A failed re-register restores the handler that was there before.
    h.transport->setReply("subscribeForDeepLink", respond("{\"success\":true,\"data\":null}"));
    int firstCalls = 0;
    CHECK(h.registerAndWait("registerDeepLinkListener", {{"onDeepLinking", [&](const JsonValue&) { ++firstCalls; }}})
              .success);
    h.transport->setReply("subscribeForDeepLink", respond("{\"success\":false}"));
    CHECK(!h.registerAndWait("registerDeepLinkListener", {{"onDeepLinking", [](const JsonValue&) {}}}).success);
    h.transport->emitEvent("{\"event\":\"onDeepLinking\",\"data\":{\"status\":\"FOUND\"}}");
    CHECK(h.pumpUntil([&] { return firstCalls == 1; }));
}

TEST("T-CORE-03", "Chain order: deep-link listener before init") {
    Harness h;
    CHECK(h.registerAndWait("registerDeepLinkListener", {{"onDeepLinking", [](const JsonValue&) {}}}).success);
    CHECK(h.run("init", parse("{\"devKey\":\"KEY\"}")).success);
    const std::vector<std::string> expected = {"subscribeForDeepLink", "setPluginInfo", "init"};
    CHECK(h.transport->wireMethods() == expected);
}

TEST("T-CORE-04", "Deep-link status normalisation") {
    CHECK(deepLinkStatusFromWire("FOUND") == DeepLinkStatus::Found);
    CHECK(deepLinkStatusFromWire("found") == DeepLinkStatus::Found);
    CHECK(deepLinkStatusFromWire("NOT_FOUND") == DeepLinkStatus::NotFound);
    CHECK(deepLinkStatusFromWire("notFound") == DeepLinkStatus::NotFound);
    CHECK(deepLinkStatusFromWire("not-found") == DeepLinkStatus::NotFound);
    CHECK(deepLinkStatusFromWire("ERROR") == DeepLinkStatus::Error);
    CHECK(deepLinkStatusFromWire("failure") == DeepLinkStatus::Error);
    CHECK(deepLinkStatusFromWire("something-else") == DeepLinkStatus::Error);

    NlohmannCodec codec;
    DeepLinkResult found = parseDeepLinkPayload(
        parse("{\"status\":\"NOT_FOUND\",\"deepLink\":{\"deep_link_value\":\"shoes\"}}"), &codec);
    CHECK(found.status == DeepLinkStatus::Found);  // a non-empty deep link wins
    CHECK_EQ(found.deepLink.find("deep_link_value")->asString(), std::string("shoes"));

    DeepLinkResult asString =
        parseDeepLinkPayload(parse("{\"status\":\"FOUND\",\"deepLink\":\"{\\\"a\\\":1}\"}"), &codec);
    CHECK(asString.status == DeepLinkStatus::Found);
    CHECK_EQ(asString.deepLink.find("a")->asInt(), 1);

    DeepLinkResult error = parseDeepLinkPayload(parse("{\"status\":\"failure\",\"error\":{\"code\":3}}"), &codec);
    CHECK(error.status == DeepLinkStatus::Error);
    CHECK_EQ(error.error, std::string("{\"code\":3}"));

    DeepLinkResult empty = parseDeepLinkPayload(parse("{\"status\":\"notFound\"}"), &codec);
    CHECK(empty.status == DeepLinkStatus::NotFound);
    CHECK_EQ(empty.deepLink.size(), 0u);
}

TEST("T-CORE-05", "Decode the conversion event payload") {
    Harness h;
    JsonValue received;
    bool got = false;
    CHECK(h.registerAndWait("registerConversionListener",
                            {{"onConversionDataSuccess", [&](const JsonValue& p) {
                                  received = p;
                                  got = true;
                              }}})
              .success);
    h.transport->emitEvent(
        "{\"event\":\"onConversionDataSuccess\",\"data\":{\"af_status\":\"Organic\",\"is_first_launch\":true,"
        "\"nested\":{\"list\":[1,2.5,\"x\"]}}}");
    CHECK(h.pumpUntil([&] { return got; }));
    CHECK_EQ(received.find("af_status")->asString(), std::string("Organic"));
    CHECK(received.find("is_first_launch")->asBool());
    const JsonValue* list = resolvePointer(received, "/nested/list");
    CHECK(list != nullptr && list->size() == 3);
    CHECK_EQ(received.toJson(),
             std::string("{\"af_status\":\"Organic\",\"is_first_launch\":true,\"nested\":{\"list\":[1,2.5,\"x\"]}}"));
}

TEST("T-CORE-06", "Unregister deep link clears the handler") {
    Harness h;
    int calls = 0;
    CHECK(h.registerAndWait("registerDeepLinkListener", {{"onDeepLinking", [&](const JsonValue&) { ++calls; }}})
              .success);
    CHECK(h.run("unregisterDeepLinkListener").success);
    CHECK(!h.client->hasHandler("onDeepLinking"));
    h.transport->emitEvent("{\"event\":\"onDeepLinking\",\"data\":{}}");
    h.pumpUntil([] { return false; }, std::chrono::milliseconds(30));
    CHECK_EQ(calls, 0);
    const std::vector<std::string> sent = h.transport->wireMethods();
    CHECK_EQ(sent.back(), std::string("unsubscribeForDeepLink"));

    // iOS has no native unregister: the call succeeds locally and sends nothing.
    Harness ios(Platform::Ios);
    CHECK(ios.registerAndWait("registerDeepLinkListener", {{"onDeepLinking", [&](const JsonValue&) { ++calls; }}})
              .success);
    const RpcResult local = ios.run("unregisterDeepLinkListener");
    CHECK(local.success);
    CHECK_EQ(ios.transport->wireMethods().size(), 1u);
    ios.transport->emitEvent("{\"event\":\"onDeepLinkReceived\",\"data\":{}}");
    ios.pumpUntil([] { return false; }, std::chrono::milliseconds(30));
    CHECK_EQ(calls, 0);
}

TEST("T-CORE-07", "Unregister conversion clears the handler") {
    Harness h;
    int calls = 0;
    CHECK(h.registerAndWait("registerConversionListener",
                            {{"onConversionDataSuccess", [&](const JsonValue&) { ++calls; }},
                             {"onConversionDataFail", [&](const JsonValue&) { ++calls; }}})
              .success);
    CHECK(h.run("unregisterConversionListener").success);
    CHECK(!h.client->hasHandler("onConversionDataSuccess"));
    CHECK(!h.client->hasHandler("onConversionDataFail"));
    h.transport->emitEvent("{\"event\":\"onConversionDataSuccess\",\"data\":{}}");
    h.transport->emitEvent("{\"event\":\"onConversionDataFail\",\"data\":{}}");
    h.pumpUntil([] { return false; }, std::chrono::milliseconds(30));
    CHECK_EQ(calls, 0);
}

TEST("T-CORE-08", "JSON object decode keeps numbers and nesting") {
    const std::string text =
        "{\"i\":42,\"neg\":-7,\"big\":9007199254740993,\"d\":1.5,\"t\":true,\"f\":false,\"n\":null,"
        "\"o\":{\"a\":[1,{\"b\":\"c\"}]},\"s\":\"q\\\"uote\\u00e9\"}";
    const JsonValue value = parse(text);
    CHECK(value.find("i")->isInteger());
    CHECK_EQ(value.find("i")->asInt(), 42);
    CHECK_EQ(value.find("neg")->asInt(), -7);
    CHECK_EQ(value.find("big")->asInt(), 9007199254740993LL);
    CHECK(value.find("d")->type() == JsonValue::Type::Double);
    CHECK_EQ(value.find("d")->asDouble(), 1.5);
    CHECK(value.find("t")->asBool());
    CHECK(!value.find("f")->asBool());
    CHECK(value.find("n")->isNull());
    CHECK_EQ(resolvePointer(value, "/o/a/1/b")->asString(), std::string("c"));
    // Round trip through our writer and back gives the same value.
    CHECK(parse(value.toJson()) == value);
    CHECK_EQ(value.find("s")->asString(), std::string("q\"uote\xC3\xA9"));
}

TEST("T-CORE-09", "start sends the awaitResponse param") {
    Harness h;
    CHECK(h.run("start", parse("{\"awaitResponse\":false}")).success);
    const Json request = h.lastRequest();
    CHECK_EQ(request["method"].get<std::string>(), std::string("start"));
    CHECK(request["params"].contains("awaitResponse"));
    CHECK(request["params"]["awaitResponse"] == false);
}

TEST("T-CORE-10", "logAdRevenue sends the mediation network wire value") {
    for (Platform platform : {Platform::Android, Platform::Ios}) {
        Harness h(platform);
        CHECK(h.run("logAdRevenue", parse("{\"monetizationNetwork\":\"m\",\"mediationNetwork\":\"applovinMax\","
                                          "\"currencyIso4217Code\":\"USD\",\"revenue\":1.25}"))
                  .success);
        const Json params = h.lastRequest()["params"];
        const std::string wire = params["mediationNetwork"].get<std::string>();
        CHECK(wire != "applovinMax");
        if (platform == Platform::Android) {
            CHECK_EQ(wire, std::string("applovin_max"));
        }
        CHECK(params["revenue"] == 1.25);
    }
    // A key with no wire value is rejected before it reaches the transport.
    Harness bad;
    const RpcResult rejected = bad.run("logAdRevenue", parse("{\"mediationNetwork\":\"notANetwork\"}"));
    CHECK(!rejected.success);
    CHECK_EQ(rejected.error.code, std::string(ErrorCode::kInvalidParams));
    CHECK(bad.transport->requests().empty());
}

TEST("T-CORE-11", "setLogLevel Android transform") {
    Harness h;
    CHECK(h.run("setLogLevel", parse("{\"logLevel\":\"debug\"}")).success);
    CHECK_EQ(h.lastRequest()["params"]["logLevel"].get<std::string>(), std::string("DEBUG"));

    Harness ios(Platform::Ios);
    const RpcResult unsupported = ios.run("setLogLevel", parse("{\"logLevel\":\"debug\"}"));
    CHECK(!unsupported.success);
    CHECK_EQ(unsupported.error.code, std::string(ErrorCode::kUnsupportedPlatform));
}

TEST("T-CORE-12", "validateAndLogInAppPurchase Android transform") {
    const JsonValue params = parse(
        "{\"purchase\":{\"purchaseType\":\"oneTimePurchase\",\"purchaseToken\":\"tok\",\"productId\":\"p1\","
        "\"transactionId\":\"t1\"},\"additionalParameters\":{\"k\":\"v\"}}");
    Harness h;
    CHECK(h.run("validateAndLogInAppPurchase", params).success);
    const Json android = h.lastRequest()["params"];
    CHECK_EQ(android["purchaseType"].get<std::string>(), std::string("one_time_purchase"));
    CHECK_EQ(android["purchaseToken"].get<std::string>(), std::string("tok"));
    CHECK_EQ(android["productId"].get<std::string>(), std::string("p1"));
    CHECK_EQ(android["additionalParameters"]["k"].get<std::string>(), std::string("v"));

    Harness ios(Platform::Ios);
    CHECK(ios.run("validateAndLogInAppPurchase", params).success);
    const Json iosParams = ios.lastRequest()["params"];
    CHECK_EQ(iosParams["product"]["productId"].get<std::string>(), std::string("p1"));
    CHECK_EQ(iosParams["transaction"]["transactionId"].get<std::string>(), std::string("t1"));
    CHECK_EQ(iosParams["transaction"]["purchaseType"].get<std::string>(), std::string("oneTimePurchase"));
}

TEST("T-CORE-13", "RPC envelope data unwrap") {
    NlohmannCodec codec;
    const RpcResult r = RpcClient::decodeResponse(
        "{\"success\":true,\"data\":{\"a\":1,\"b\":[true]},\"error\":null}", ResultKind::Object, codec);
    CHECK(r.success);
    CHECK_EQ(r.dataJson, std::string("{\"a\":1,\"b\":[true]}"));
    const RpcResult none = RpcClient::decodeResponse("{\"success\":true}", ResultKind::None, codec);
    CHECK(none.success);
    CHECK_EQ(none.dataJson, std::string("null"));
}

TEST("T-CORE-14", "Raw field extraction") {
    NlohmannCodec codec;
    const char* cases[][2] = {
        {"{\"x\":1}", "{\"x\":1}"}, {"[1,\"a\"]", "[1,\"a\"]"}, {"\"str\"", "\"str\""},
        {"12.5", "12.5"},          {"-3", "-3"},               {"true", "true"},
        {"false", "false"},        {"null", "null"},
    };
    for (const auto& c : cases) {
        const RpcResult r = RpcClient::decodeResponse(std::string("{\"success\":true,\"data\":") + c[0] + "}",
                                                      ResultKind::Object, codec);
        CHECK(r.success);
        CHECK_EQ(r.dataJson, std::string(c[1]));
    }
}

TEST("T-CORE-15", "setPluginInfo params match the metadata") {
    Harness h;
    CHECK(h.run("init", parse("{\"devKey\":\"KEY\"}")).success);
    const auto requests = h.transport->requests();
    CHECK(requests.size() == 2);
    if (requests.size() == 2) {
        const Json info = Json::parse(requests[0]);
        CHECK_EQ(info["method"].get<std::string>(), std::string("setPluginInfo"));
        CHECK_EQ(info["params"]["plugin"].get<std::string>(), std::string("unreal"));
        CHECK_EQ(info["params"]["pluginVersion"].get<std::string>(), std::string("7.0.0"));
    }
}

// ---------------------------------------------------------------------------
// New for Unreal
// ---------------------------------------------------------------------------

TEST("T-CORE-20", "setPluginInfo is sent exactly once") {
    Harness h;
    CHECK(h.run("init", parse("{\"devKey\":\"KEY\"}")).success);
    CHECK(h.run("init", parse("{\"devKey\":\"KEY\"}")).success);
    const std::vector<std::string> expected = {"setPluginInfo", "init", "init"};
    CHECK(h.transport->wireMethods() == expected);

    // A failed setPluginInfo fails init and is retried on the next init.
    Harness retry;
    retry.transport->setReply("setPluginInfo", respond("{\"success\":false}"));
    CHECK(!retry.run("init", parse("{\"devKey\":\"KEY\"}")).success);
    retry.transport->setReply("setPluginInfo", respond("{\"success\":true}"));
    CHECK(retry.run("init", parse("{\"devKey\":\"KEY\"}")).success);
    const std::vector<std::string> retried = {"setPluginInfo", "setPluginInfo", "init"};
    CHECK(retry.transport->wireMethods() == retried);
}

TEST("T-CORE-21", "additionalParams.engine_version") {
    Harness h(Platform::Ios);
    CHECK(h.run("init", parse("{\"devKey\":\"KEY\",\"appId\":\"123\"}")).success);
    const Json info = Json::parse(h.transport->requests().front());
    CHECK_EQ(info["params"]["additionalParams"]["engine_version"].get<std::string>(), std::string("5.7.1"));
    const std::vector<std::string> sent = h.transport->wireMethods();
    CHECK_EQ(sent.back(), std::string("initialize"));
}

TEST("T-CORE-22", "Wire order with concurrent callers") {
    Harness h;
    constexpr int kThreads = 4;
    constexpr int kPerThread = 25;
    std::atomic<int> completed{0};
    std::vector<std::thread> threads;
    for (int t = 0; t < kThreads; ++t) {
        threads.emplace_back([&h, &completed, t] {
            for (int i = 0; i < kPerThread; ++i) {
                h.client->execute("setCustomerUserId",
                                  parse("{\"customerId\":\"" + std::to_string(t) + ":" + std::to_string(i) + "\"}"),
                                  [&completed](const RpcResult&) { ++completed; });
            }
        });
    }
    for (auto& thread : threads) {
        thread.join();
    }
    CHECK(h.pumpUntil([&] { return completed.load() == kThreads * kPerThread; }));

    const auto requests = h.transport->requests();
    CHECK_EQ(requests.size(), static_cast<std::size_t>(kThreads * kPerThread));
    std::vector<int> next(kThreads, 0);
    bool ordered = true;
    for (const auto& request : requests) {
        const Json j = Json::parse(request);
        std::string id;
        for (auto it = j["params"].begin(); it != j["params"].end(); ++it) {
            id = it.value().get<std::string>();
        }
        const auto colon = id.find(':');
        const int t = std::stoi(id.substr(0, colon));
        const int i = std::stoi(id.substr(colon + 1));
        ordered = ordered && (i == next[t]);
        next[t] = i + 1;
    }
    CHECK(ordered);
    const auto callers = h.transport->callerThreads();
    CHECK(std::all_of(callers.begin(), callers.end(), [&](std::thread::id id) { return id == callers.front(); }));
}

TEST("T-CORE-23", "No string-search success detection") {
    NlohmannCodec codec;
    const RpcResult r = RpcClient::decodeResponse(
        "{\"success\":false,\"data\":{\"note\":\"\\\"success\\\":true\"},\"error\":{\"code\":7,\"message\":\"m\"}}",
        ResultKind::None, codec);
    CHECK(!r.success);
    CHECK_EQ(r.error.code, std::string("7"));
    CHECK_EQ(r.error.message, std::string("m"));
    const RpcResult noFlag = RpcClient::decodeResponse("{\"data\":\"\\\"success\\\":true\"}", ResultKind::None, codec);
    CHECK(!noFlag.success);
    CHECK_EQ(noFlag.error.code, std::string(ErrorCode::kInvalidResponse));
    // The bridges' 504 is the documented timeout code; other codes pass through.
    const RpcResult timedOut = RpcClient::decodeResponse(
        "{\"success\":false,\"error\":{\"code\":504,\"message\":\"m\"}}", ResultKind::None, codec);
    CHECK_EQ(timedOut.error.code, std::string(ErrorCode::kTimeout));
    const RpcResult notReady = RpcClient::decodeResponse(
        "{\"success\":false,\"error\":{\"code\":503,\"message\":\"m\"}}", ResultKind::None, codec);
    CHECK_EQ(notReady.error.code, std::string("503"));
}

TEST("T-CORE-24", "Completes exactly once") {
    // The task itself ignores a second result.
    RpcTaskState task;
    int calls = 0;
    std::string code;
    task.addCompletion([&](const RpcResult& r) {
        ++calls;
        code = r.error.code;
    });
    CHECK(task.finish(RpcResult::failure(ErrorCode::kTimeout, "timed out")));
    RpcResult late;
    late.success = true;
    CHECK(!task.finish(late));
    CHECK_EQ(calls, 1);
    CHECK_EQ(code, std::string(ErrorCode::kTimeout));
    CHECK(!task.result().success);

    // Through the client: the transport reports a timeout; one completion with that code.
    Harness h;
    ScriptedTransport::Reply timeout;
    timeout.delivered = false;
    timeout.error = {ErrorCode::kTimeout, "native call timed out"};
    h.transport->setReply("stop", timeout);
    int completions = 0;
    RpcResult out;
    h.client->execute("stop", parse("{\"isStopped\":true}"), [&](const RpcResult& r) {
        ++completions;
        out = r;
    });
    CHECK(h.pumpUntil([&] { return completions == 1; }));
    h.pumpUntil([] { return false; }, std::chrono::milliseconds(20));
    CHECK_EQ(completions, 1);
    CHECK_EQ(out.error.code, std::string(ErrorCode::kTimeout));
}

TEST("T-CORE-25", "Transport failures become structured errors") {
    struct Case {
        ScriptedTransport::Reply reply;
        const char* code;
    };
    ScriptedTransport::Reply malformed = respond("{not json");
    ScriptedTransport::Reply empty = respond("");
    ScriptedTransport::Reply thrown;
    thrown.throwException = true;
    ScriptedTransport::Reply undelivered;
    undelivered.delivered = false;
    undelivered.error.message = "bridge missing";
    const Case cases[] = {
        {malformed, ErrorCode::kInvalidResponse},
        {empty, ErrorCode::kInvalidResponse},
        {thrown, ErrorCode::kTransportError},
        {undelivered, ErrorCode::kTransportError},
    };
    for (const Case& c : cases) {
        Harness h;
        h.transport->setReply("stop", c.reply);
        const RpcResult r = h.run("stop", parse("{\"isStopped\":true}"));
        CHECK(!r.success);
        CHECK(r.hasError);
        CHECK_EQ(r.error.code, std::string(c.code));
        CHECK(!r.error.message.empty());
    }
}

TEST("T-CORE-26", "Unknown rpcEvent") {
    Harness h;
    int calls = 0;
    CHECK(h.registerAndWait("registerSessionReadyListener", {{"onReady", [&](const JsonValue&) { ++calls; }}})
              .success);
    h.transport->emitEvent("{\"event\":\"onSomethingNew\",\"data\":{}}");
    h.transport->emitEvent("not json");
    h.transport->emitEvent("{\"event\":\"onSessionReady\",\"data\":{}}");
    CHECK(h.pumpUntil([&] { return calls == 1; }));
    CHECK(h.logged(LogLevel::Warning, "onSomethingNew"));
    CHECK(h.logged(LogLevel::Warning, "malformed"));
}

TEST("T-CORE-27", "Event routing on the game thread") {
    for (Platform platform : {Platform::Android, Platform::Ios}) {
        Harness h(platform);
        std::vector<std::string> seen;
        std::vector<std::thread::id> threads;
        auto record = [&](const std::string& name) {
            return [&, name](const JsonValue&) {
                seen.push_back(name);
                threads.push_back(std::this_thread::get_id());
            };
        };
        CHECK(h.registerAndWait("registerConversionListener", {{"onConversionDataSuccess", record("conversion")}})
                  .success);
        CHECK(h.registerAndWait("registerDeepLinkListener", {{"onDeepLinking", record("deeplink")}}).success);
        CHECK(h.registerAndWait("registerSessionReadyListener", {{"onReady", record("ready")}}).success);

        const std::string deepLinkEvent = platform == Platform::Android ? "onDeepLinking" : "onDeepLinkReceived";
        std::thread native([&] {
            h.transport->emitEvent("{\"event\":\"onConversionDataSuccess\",\"data\":{}}");
            h.transport->emitEvent("{\"event\":\"" + deepLinkEvent + "\",\"data\":{}}");
            h.transport->emitEvent("{\"event\":\"onSessionReady\",\"data\":null}");
        });
        native.join();
        CHECK(seen.empty());  // nothing runs until the game thread drains
        CHECK(h.pumpUntil([&] { return seen.size() == 3; }));
        const std::vector<std::string> expected = {"conversion", "deeplink", "ready"};
        CHECK(seen == expected);
        CHECK(std::all_of(threads.begin(), threads.end(),
                          [](std::thread::id id) { return id == std::this_thread::get_id(); }));
    }
}

TEST("T-CORE-29", "Serial queue behaviour is explicit") {
    Harness h;
    ScriptedTransport::Reply slow;
    slow.delay = std::chrono::milliseconds(500);
    h.transport->setReply("validateAndLogInAppPurchase", slow);

    const auto start = std::chrono::steady_clock::now();
    std::chrono::steady_clock::duration fastDoneAt{};
    bool fastDone = false;
    h.client->execute("validateAndLogInAppPurchase",
                      parse("{\"purchase\":{\"purchaseType\":\"subscription\",\"purchaseToken\":\"t\","
                            "\"productId\":\"p\"}}"));
    h.client->execute("stop", parse("{\"isStopped\":false}"), [&](const RpcResult&) {
        fastDoneAt = std::chrono::steady_clock::now() - start;
        fastDone = true;
    });
    CHECK(h.pumpUntil([&] { return fastDone; }));
    // Accepted Phase 1 cost: the fast call waits for the slow one.
    CHECK(fastDoneAt >= std::chrono::milliseconds(450));
}

TEST("T-CORE-30", "Typed value decoding") {
    NlohmannCodec codec;
    RpcResult s = RpcClient::decodeResponse("{\"success\":true,\"data\":\"abc-123\"}", ResultKind::String, codec);
    CHECK(s.success && s.hasValue);
    CHECK_EQ(s.stringValue, std::string("abc-123"));
    CHECK_EQ(s.dataJson, std::string("\"abc-123\""));

    RpcResult nullable =
        RpcClient::decodeResponse("{\"success\":true,\"data\":null}", ResultKind::NullableString, codec);
    CHECK(nullable.success);
    CHECK(!nullable.hasValue);

    RpcResult strict = RpcClient::decodeResponse("{\"success\":true,\"data\":null}", ResultKind::String, codec);
    CHECK(!strict.success);

    RpcResult t = RpcClient::decodeResponse("{\"success\":true,\"data\":true}", ResultKind::Boolean, codec);
    RpcResult f = RpcClient::decodeResponse("{\"success\":true,\"data\":false}", ResultKind::Boolean, codec);
    CHECK(t.success && t.hasValue && t.boolValue);
    CHECK(f.success && f.hasValue && !f.boolValue);

    RpcResult mismatch = RpcClient::decodeResponse("{\"success\":true,\"data\":5}", ResultKind::Boolean, codec);
    CHECK(!mismatch.success);
    CHECK_EQ(mismatch.error.code, std::string(ErrorCode::kInvalidResult));
    CHECK_EQ(mismatch.dataJson, std::string("5"));

    // The method table drives the decoding.
    Harness h;
    h.transport->setReply("getAppsFlyerUID", respond("{\"success\":true,\"data\":\"uid-1\"}"));
    h.transport->setReply("isStopped", respond("{\"success\":true,\"data\":true}"));
    const RpcResult uid = h.run("getAppsFlyerUID");
    CHECK(uid.hasValue);
    CHECK_EQ(uid.stringValue, std::string("uid-1"));
    const RpcResult stopped = h.run("isStopped");
    CHECK(stopped.hasValue && stopped.boolValue);
}

// ---------------------------------------------------------------------------
// Extra behaviour from P1-04
// ---------------------------------------------------------------------------

TEST("T-CORE-X1", "Unknown method and listener misuse fail cleanly") {
    Harness h;
    const RpcResult unknown = h.run("noSuchMethod");
    CHECK_EQ(unknown.error.code, std::string(ErrorCode::kUnknownMethod));
    const RpcResult listenerViaExecute = h.run("registerDeepLinkListener");
    CHECK_EQ(listenerViaExecute.error.code, std::string(ErrorCode::kInvalidParams));
    CHECK(h.transport->requests().empty());
}

TEST("T-CORE-X2", "Calls after shutdown complete with shutdown") {
    Harness h;
    h.client->shutdown();
    const RpcResult r = h.run("stop", parse("{\"isStopped\":true}"));
    CHECK_EQ(r.error.code, std::string(ErrorCode::kShutdown));
}

TEST("T-CORE-X5", "Shutdown fails queued calls and rolls back queued listeners") {
    Harness h;
    ScriptedTransport::Reply slow;
    slow.delay = std::chrono::milliseconds(300);
    h.transport->setReply("stop", slow);

    bool firstDone = false;
    RpcResult first;
    h.client->execute("stop", parse("{\"isStopped\":false}"), [&](const RpcResult& r) {
        first = r;
        firstDone = true;
    });
    // Wait until the slow call is running, so the next two stay queued.
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
    while (h.transport->requests().empty() && std::chrono::steady_clock::now() < deadline) {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }

    bool queuedDone = false;
    RpcResult queued;
    h.client->execute("isStopped", JsonValue::object(), [&](const RpcResult& r) {
        queued = r;
        queuedDone = true;
    });
    bool listenerDone = false;
    RpcResult listener;
    h.client->registerListener("registerDeepLinkListener", {{"onDeepLinking", [](const JsonValue&) {}}},
                               [&](const RpcResult& r) {
                                   listener = r;
                                   listenerDone = true;
                               });

    h.client->shutdown();
    CHECK(h.pumpUntil([&] { return firstDone && queuedDone && listenerDone; }));
    CHECK(first.success);  // the running call finishes normally
    CHECK_EQ(queued.error.code, std::string(ErrorCode::kShutdown));
    CHECK_EQ(listener.error.code, std::string(ErrorCode::kShutdown));
    CHECK(!h.client->hasHandler("onDeepLinking"));  // rolled back like a failed register
    const std::vector<std::string> expected = {"stop"};
    CHECK(h.transport->wireMethods() == expected);
}

TEST("T-CORE-X6", "Events queued before shutdown are not delivered after it") {
    Harness h;
    int calls = 0;
    CHECK(h.registerAndWait("registerDeepLinkListener", {{"onDeepLinking", [&](const JsonValue&) { ++calls; }}})
              .success);
    h.transport->emitEvent("{\"event\":\"onDeepLinking\",\"data\":{}}");
    CHECK(h.poster->pending() == 1u);  // posted to the game thread, not run yet
    h.client->shutdown();
    h.poster->drain();
    CHECK_EQ(calls, 0);
}

TEST("T-CORE-X7", "Request and response payloads are not logged") {
    Harness h;
    h.transport->setReply("getAppsFlyerUID", respond("{\"success\":true,\"data\":\"uid-secret\"}"));
    CHECK(h.run("init", parse("{\"devKey\":\"SECRET-DEV-KEY\"}")).success);
    CHECK(h.run("getAppsFlyerUID").success);
    std::lock_guard<std::mutex> lock(h.logMutex);
    for (const auto& entry : h.logs) {
        CHECK(entry.second.find("SECRET-DEV-KEY") == std::string::npos);
        CHECK(entry.second.find("uid-secret") == std::string::npos);
    }
}

TEST("T-CORE-X8", "asInt on doubles that do not fit int64") {
    const double inf = std::numeric_limits<double>::infinity();
    CHECK_EQ(JsonValue::fromDouble(std::nan("")).asInt(), int64_t(0));
    CHECK_EQ(JsonValue::fromDouble(inf).asInt(), int64_t(0));
    CHECK_EQ(JsonValue::fromDouble(-inf).asInt(), int64_t(0));
    CHECK_EQ(JsonValue::fromDouble(1e20).asInt(), std::numeric_limits<int64_t>::max());
    CHECK_EQ(JsonValue::fromDouble(-1e20).asInt(), std::numeric_limits<int64_t>::min());
    CHECK_EQ(JsonValue::fromDouble(9223372036854775808.0).asInt(), std::numeric_limits<int64_t>::max());
    CHECK_EQ(JsonValue::fromDouble(-9223372036854775808.0).asInt(), std::numeric_limits<int64_t>::min());
    CHECK_EQ(JsonValue::fromDouble(42.9).asInt(), int64_t(42));
    CHECK_EQ(JsonValue::fromDouble(-42.9).asInt(), int64_t(-42));
}

TEST("T-CORE-X3", "Unsupported platform") {
    Harness h(Platform::Unsupported);
    const RpcResult r = h.run("stop", parse("{\"isStopped\":true}"));
    CHECK_EQ(r.error.code, std::string(ErrorCode::kUnsupportedPlatform));
}

TEST("T-CORE-X4", "Method table matches the schema pin") {
    std::size_t count = 0;
    const MethodSpec* methods = methodSpecs(count);
    CHECK(methods != nullptr);
    CHECK_EQ(std::string(schemaVersion()), std::string(AF_PINNED_SCHEMA_VERSION));
    std::size_t publicCount = 0;
    for (std::size_t i = 0; i < count; ++i) {
        publicCount += methods[i].isPublic ? 1 : 0;
    }
    CHECK_EQ(publicCount, 80u);
    CHECK(findMethodSpec("setPluginInfo") != nullptr && !findMethodSpec("setPluginInfo")->isPublic);
    CHECK(findMethodSpec("onPause") == nullptr);
}

int main() {
    int failedTests = 0;
    for (const TestCase& test : registry()) {
        gCurrentTest = test.id;
        const int before = gFailures;
        test.body();
        const bool ok = gFailures == before;
        failedTests += ok ? 0 : 1;
        std::printf("%-5s %-11s %s\n", ok ? "PASS" : "FAIL", test.id, test.name);
    }
    std::printf("\n%zu tests, %d failed, %d checks, %d failed checks\n", registry().size(), failedTests, gChecks,
                gFailures);
    return failedTests == 0 ? 0 : 1;
}
