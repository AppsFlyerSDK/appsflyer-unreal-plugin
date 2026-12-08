// AppsFlyer SDK 7 RPC core. Engine-neutral C++17: standard library only, no Unreal headers.

#pragma once

#include "RpcCore/RpcInterfaces.h"

#include <string>

namespace AppsFlyerRpc {

enum class DeepLinkStatus { Found, NotFound, Error };

// Normalised payload of the onDeepLinking callback. Android and iOS send different status
// spellings and error shapes; this collapses them (same rules as the Cocos plugin).
struct DeepLinkResult {
    DeepLinkStatus status = DeepLinkStatus::NotFound;
    std::string error;
    JsonValue deepLink = JsonValue::object();
};

// "FOUND", "found", "NOT_FOUND", "notFound", "not-found", "ERROR", "failure", ...
// Unknown values map to Error.
DeepLinkStatus deepLinkStatusFromWire(const std::string& raw);

// `payload` is the callback data object. `codec` parses a deepLink sent as a JSON string;
// it may be null, in which case such a string is ignored.
DeepLinkResult parseDeepLinkPayload(const JsonValue& payload, const IJsonCodec* codec);

} // namespace AppsFlyerRpc
