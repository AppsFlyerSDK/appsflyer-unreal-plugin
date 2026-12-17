// Swift bridge between the plugin's C++ RPC core and AppsFlyerRPC.xcframework.
//
// Ported from AppsFlyerCocosRpcBridge.swift and AppsFlyerCocosAttribution.swift (Cocos2d-x,
// branch DELIVERY-135393-sdk7-rpc-phase3). Differences:
// - the timeout is guarded by one lock, so a late reply cannot overwrite the timeout answer
//   (the Cocos race); a late successful `initialize` still releases held deep links, because
//   the SDK is initialized whether or not the caller waited for it;
// - no `init` -> `initialize` rename: the generated method table already sends wire names;
// - events go to a handler that C++ installs; the core buffers nothing, so the handler is
//   installed before the first call;
// - deep links are sent through the internal `handleOpenURL` RPC and universal links through
//   the internal `continueUserActivity` RPC, as AppsFlyerLib is not visible to Swift here
//   (see AppsFlyerRpcSwiftInterop.h).
//
// AppsFlyerRPCBridge comes from AppsFlyerRpcSwiftInterop.h.

import Foundation

private let rpcTimeoutSeconds: TimeInterval = 30

@objc(AppsFlyerUnrealRpcBridge)
@objcMembers
public final class AppsFlyerUnrealRpcBridge: NSObject {

    /// Runs one RPC and returns `{"success":true,"data":..}` or
    /// `{"success":false,"error":{"code":..,"message":..}}`. Blocks the caller for up to 30 s.
    /// Call it from the RPC worker thread, never from the main thread.
    public static func executeRpcBlocking(_ requestJson: String) -> String {
        if Thread.isMainThread {
            return RpcResponse.error(code: 503, message: "Blocking RPC not allowed on main thread")
        }
        let method = RpcResponse.method(of: requestJson)
        let call = PendingCall()

        onMain {
            AppsFlyerRPCBridge.shared.executeJson(requestJson) { raw in
                let normalized = RpcResponse.normalize(raw)
                // The SDK is initialized even if the caller has timed out, so held links go out either way.
                if method == "initialize", RpcResponse.isSuccess(normalized) {
                    DeepLinks.markInitialized()
                }
                if !call.finish(normalized) {
                    NSLog("[AppsFlyer RPC] %@ answered after the %.0f s timeout", method ?? "?", rpcTimeoutSeconds)
                }
            }
        }
        return call.wait(seconds: rpcTimeoutSeconds)
            ?? RpcResponse.error(code: 504, message: "AppsFlyer iOS bridge did not answer within 30 s")
    }

    /// Delivers every RPC event JSON to `handler`, on the main thread.
    public static func setEventHandler(_ handler: @escaping (String) -> Void) {
        onMain {
            AppsFlyerRPCBridge.shared.setEventHandler { eventJson in
                handler(eventJson)
            }
        }
    }

    public static func removeEventHandler() {
        onMain {
            AppsFlyerRPCBridge.shared.removeEventHandler()
        }
    }

    /// Custom-scheme deep link. Held until `initialize` succeeds, then sent to the SDK.
    /// Safe from any thread.
    public static func handleOpen(_ url: URL) {
        onMain {
            DeepLinks.deliver(.openUrl(url))
        }
    }

    /// Universal link from `application:continueUserActivity:restorationHandler:`. Held until
    /// `initialize` succeeds, then sent to the SDK. Safe from any thread.
    public static func continueUserActivity(_ url: URL, activityType: String) {
        onMain {
            DeepLinks.deliver(.userActivity(url, activityType))
        }
    }

    private static func onMain(_ body: @escaping () -> Void) {
        if Thread.isMainThread {
            body()
        } else {
            DispatchQueue.main.async(execute: body)
        }
    }
}

// MARK: - Blocking call

/// One reply slot. `finish` and the timeout in `wait` take the same lock, so exactly one of them wins.
private final class PendingCall: @unchecked Sendable {
    private let lock = NSLock()
    private let done = DispatchSemaphore(value: 0)
    private var response: String?
    private var timedOut = false

    /// Stores the reply. Returns false when the caller has already timed out.
    func finish(_ value: String) -> Bool {
        lock.lock()
        defer { lock.unlock() }
        if timedOut {
            return false
        }
        response = value
        done.signal()
        return true
    }

    func wait(seconds: TimeInterval) -> String? {
        if done.wait(timeout: .now() + seconds) == .timedOut {
            lock.lock()
            defer { lock.unlock() }
            // The reply may have landed between the timeout and the lock.
            if let response {
                return response
            }
            timedOut = true
            return nil
        }
        lock.lock()
        defer { lock.unlock() }
        return response
    }
}

// MARK: - Deep links (port of AppsFlyerCocosAttribution, main thread only)

private enum DeepLinks {
    enum Link {
        case openUrl(URL)
        case userActivity(URL, String)
    }

    private static var initialized = false
    private static var pending: Link?

    static func markInitialized() {
        DispatchQueue.main.async {
            initialized = true
            if let link = pending {
                pending = nil
                NSLog("[AF_DeepLink] initialize succeeded, sending held link")
                send(link)
            }
        }
    }

    static func deliver(_ link: Link) {
        guard initialized else {
            // Only the latest link matters, as in the Cocos bridge.
            if pending != nil {
                NSLog("[AF_DeepLink] replacing an earlier held link")
            }
            NSLog("[AF_DeepLink] held until initialize succeeds: %@", describe(link))
            pending = link
            return
        }
        send(link)
    }

    private static func send(_ link: Link) {
        let method: String
        let params: [String: Any]
        switch link {
        case .openUrl(let url):
            method = "handleOpenURL"
            params = ["url": url.absoluteString]
        case .userActivity(let url, let activityType):
            method = "continueUserActivity"
            params = ["url": url.absoluteString, "activityType": activityType]
        }
        guard let json = RpcResponse.jsonString(["method": method, "params": params]) else {
            NSLog("[AF_DeepLink] could not encode %@", method)
            return
        }
        NSLog("[AF_DeepLink] sending to SDK: %@", describe(link))
        AppsFlyerRPCBridge.shared.executeJson(json) { raw in
            let normalized = RpcResponse.normalize(raw)
            if RpcResponse.isSuccess(normalized) {
                NSLog("[AF_DeepLink] %@ accepted by SDK", method)
            } else {
                NSLog("[AF_DeepLink] %@ failed: %@", method, normalized)
            }
        }
    }

    private static func describe(_ link: Link) -> String {
        switch link {
        case .openUrl(let url):
            return "handleOpenURL \(url.absoluteString)"
        case .userActivity(let url, let activityType):
            return "continueUserActivity \(url.absoluteString) (\(activityType))"
        }
    }
}

// MARK: - Response envelope (Android-aligned JSON for the C++ core)

private enum RpcResponse {
    static func error(code: Int, message: String) -> String {
        jsonString(["success": false, "error": ["code": code, "message": message]])
            ?? #"{"success":false,"error":{"code":500,"message":"encode failed"}}"#
    }

    /// Maps the AppsFlyerRPC `{"id","result","error"}` envelope to `{success,data|error}`.
    /// A result that is not an object with "success" is passed through as data.
    static func normalize(_ raw: String) -> String {
        guard let envelope = parse(raw) as? [String: Any] else {
            return error(code: 500, message: "Failed to parse RPC response")
        }
        if let envelopeError = envelope["error"] as? [String: Any], !envelopeError.isEmpty {
            return error(code: intCode(envelopeError["code"]) ?? 500,
                         message: (envelopeError["message"] as? String) ?? "RPC error")
        }

        var data: Any = NSNull()
        if let result = envelope["result"] as? [String: Any], result["success"] != nil {
            if let success = result["success"] as? Bool, !success {
                let message = (result["error"] as? String) ?? (result["message"] as? String) ?? "RPC operation failed"
                return error(code: intCode(result["errorCode"]) ?? 500, message: message)
            }
            data = result["data"] ?? NSNull()
        } else if let result = envelope["result"], !(result is NSNull) {
            data = result
        }
        return jsonString(["success": true, "data": data]) ?? error(code: 500, message: "Failed to encode RPC response")
    }

    static func isSuccess(_ normalized: String) -> Bool {
        ((parse(normalized) as? [String: Any])?["success"] as? Bool) ?? false
    }

    static func method(of requestJson: String) -> String? {
        (parse(requestJson) as? [String: Any])?["method"] as? String
    }

    static func jsonString(_ object: [String: Any]) -> String? {
        guard JSONSerialization.isValidJSONObject(object),
              let data = try? JSONSerialization.data(withJSONObject: object) else {
            return nil
        }
        return String(data: data, encoding: .utf8)
    }

    private static func parse(_ text: String) -> Any? {
        guard let data = text.data(using: .utf8) else {
            return nil
        }
        return try? JSONSerialization.jsonObject(with: data, options: [.fragmentsAllowed])
    }

    private static func intCode(_ value: Any?) -> Int? {
        if let number = value as? NSNumber {
            return number.intValue
        }
        if let text = value as? String {
            return Int(text)
        }
        return nil
    }
}
