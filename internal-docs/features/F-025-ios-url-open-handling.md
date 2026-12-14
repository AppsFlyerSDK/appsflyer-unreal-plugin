---
id: F-025
name: iOS URL Open Handling
type: deepLinking
platform: ios
status: active
last_verified: 2026-12-14
depends_on: [F-001]
---

## Business Purpose
Forwards URL-scheme opens to the AppsFlyer SDK so direct deep links and re-engagement attribution work on iOS.

> TODO: enrich from product specs — provide a Notion database URL and re-run Phase 4 to fill this automatically.

---

## Trigger
Each time iOS opens the app with a URL (`application:openURL:...`), after `configure()` registered the handler.

---

## Call Chain
Paths in brackets are relative to `AppsFlyerSDK/Source/AppsFlyerSDK/`; `file:symbol` names the function.

```
configure() → FIOSCoreDelegates::OnOpenURL.AddStatic(&OnOpenURL)          [Private/AppsFlyerSDKBlueprint.cpp:configure]
OnOpenURL(UIApplication*, NSURL*, NSString* sourceApplication, id annotation)
  → dispatch_async(main) → [[AppsFlyerLib shared] handleOpenURL:sourceApplication:withAnnotation:]
```

---

## Files
| File | Role |
|------|------|
| `AppsFlyerSDK/Source/AppsFlyerSDK/Private/AppsFlyerSDKBlueprint.cpp` | `OnOpenURL` and its registration in `configure()` |

---

## Input / Output
| | |
|--|--|
| **Input** | URL, source application, annotation. |
| **Output** | URL handed to the SDK; results would come back through F-024. |

---

## Tests
No automated tests exist in this repository and there is no CI build.

---

## Known Limitations
- Universal Links (`application:continueUserActivity:restorationHandler:`) are not forwarded to `continueUserActivity:`; `docs/deeplink.md` describes Universal Link setup, but nothing in the plugin passes the `NSUserActivity` to the SDK (not verified on device).
- A URL that opens the app before `configure()` ran, or when `configure()` skipped its block (empty `appleAppID`), is not forwarded.
- Android deep links rely on the SDK reading the activity intent; the plugin does not forward `onNewIntent` (not verified on device).

---

## Dependencies
```mermaid
flowchart LR
    F025["F-025 · iOS URL Open Handling"]:::deepLinking
    F001["F-001 · SDK Initialization (configure at module startup)"]:::sdkCore
    F025 -->|"registered during"| F001
    classDef sdkCore fill:#4C6EF5,color:#fff
    classDef deepLinking fill:#E64980,color:#fff
```
