// AppsFlyer SDK 7 RPC core. Engine-neutral C++17: standard library only, no Unreal headers.

#pragma once

#include "RpcCore/RpcJson.h"

#include <cstddef>
#include <functional>
#include <string>

namespace AppsFlyerRpc {

enum class Platform { Android, Ios, Unsupported };

const char* platformName(Platform platform);

// Error codes produced by the core. Native errors keep the code the bridge sent.
namespace ErrorCode {
constexpr const char* kUnknownMethod = "unknown_method";
constexpr const char* kUnsupportedPlatform = "unsupported_platform";
constexpr const char* kTransportError = "transport_error";
constexpr const char* kInvalidResponse = "invalid_response";
constexpr const char* kInvalidResult = "invalid_result";
constexpr const char* kInvalidParams = "invalid_params";
constexpr const char* kNativeError = "native_error";
constexpr const char* kTimeout = "timeout";
constexpr const char* kNotStarted = "not_started";
constexpr const char* kShutdown = "shutdown";
} // namespace ErrorCode

struct RpcError {
    std::string code;
    std::string message;
};

// How the `data` member of a successful response is decoded.
enum class ResultKind { None, String, NullableString, Boolean, Object };

struct RpcResult {
    bool success = false;
    // `data` from the response envelope, re-encoded as compact JSON ("null" when absent).
    std::string dataJson = "null";
    JsonValue data;
    bool hasError = false;
    RpcError error;

    // Typed value for ResultKind::String / NullableString / Boolean.
    bool hasValue = false;
    std::string stringValue;
    bool boolValue = false;

    static RpcResult failure(std::string code, std::string message);
};

using Completion = std::function<void(const RpcResult&)>;
using CallbackHandler = std::function<void(const JsonValue& payload)>;

enum class LogLevel { Verbose, Info, Warning, Error };
using Logger = std::function<void(LogLevel level, const std::string& message)>;

// ---------------------------------------------------------------------------
// Method table. The data is generated from the RPC schema by
// tools/af-schema-compiler into Private/Generated/AppsFlyerRpcMethods.cpp.
// ---------------------------------------------------------------------------

struct ValueMapEntry {
    const char* key;
    const char* value;
};

// One wire field: copy public field `from` (optionally the `path` inside it) to the
// wire pointer `target`, translating string values through `valueMap` when present.
struct MappingEntry {
    const char* target;
    const char* from;
    const char* path;  // nullptr: the whole public field
    const ValueMapEntry* valueMap;
    std::size_t valueMapSize;
};

struct PlatformSpec {
    const char* wireMethod;  // nullptr: not available on this platform
    const MappingEntry* mappings;
    std::size_t mappingCount;
};

struct CallbackSpec {
    const char* name;           // public callback name, e.g. "onConversionDataSuccess"
    const char* androidEvent;   // rpcEvent name on Android, or nullptr
    const char* iosEvent;       // rpcEvent name on iOS, or nullptr
};

struct MethodSpec {
    const char* name;  // schema method name
    bool isPublic;     // false: internal, used by the plugin itself (e.g. setPluginInfo)
    PlatformSpec android;
    PlatformSpec ios;
    ResultKind result;
    const CallbackSpec* callbacks;  // listener register methods only
    std::size_t callbackCount;
    const char* unregisters;  // for unregister* methods: the register method they undo
};

const PlatformSpec& platformSpec(const MethodSpec& method, Platform platform);

// Implemented by the generated method table.
const MethodSpec* findMethodSpec(const std::string& name);
const MethodSpec* methodSpecs(std::size_t& count);
const char* schemaVersion();

} // namespace AppsFlyerRpc
