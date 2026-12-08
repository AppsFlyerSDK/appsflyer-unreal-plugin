#include "RpcCore/RpcDeepLink.h"

#include <cctype>

namespace AppsFlyerRpc {

DeepLinkStatus deepLinkStatusFromWire(const std::string& raw) {
    std::string normalized;
    normalized.reserve(raw.size());
    for (const char ch : raw) {
        if (ch == '_' || ch == '-' || ch == ' ') {
            continue;
        }
        normalized.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(ch))));
    }
    if (normalized == "found") {
        return DeepLinkStatus::Found;
    }
    if (normalized == "notfound") {
        return DeepLinkStatus::NotFound;
    }
    return DeepLinkStatus::Error;
}

DeepLinkResult parseDeepLinkPayload(const JsonValue& payload, const IJsonCodec* codec) {
    DeepLinkResult result;
    if (!payload.isObject()) {
        return result;
    }

    if (const JsonValue* status = payload.find("status")) {
        if (status->isString()) {
            result.status = deepLinkStatusFromWire(status->asString());
        }
    }

    if (const JsonValue* error = payload.find("error")) {
        if (error->isString()) {
            result.error = error->asString();
        } else if (!error->isNull()) {
            result.error = error->toJson();
        }
    }

    if (const JsonValue* deepLink = payload.find("deepLink")) {
        if (deepLink->isObject()) {
            result.deepLink = *deepLink;
        } else if (deepLink->isString() && codec != nullptr) {
            JsonValue parsed;
            std::string parseError;
            if (codec->parse(deepLink->asString(), parsed, parseError) && parsed.isObject()) {
                result.deepLink = parsed;
            }
        }
    }

    if (result.status == DeepLinkStatus::NotFound && result.deepLink.size() > 0) {
        result.status = DeepLinkStatus::Found;
    }
    return result;
}

} // namespace AppsFlyerRpc
