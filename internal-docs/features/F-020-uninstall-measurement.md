---
id: F-020
name: Uninstall Measurement (push token)
type: measurement
platform: both
status: active
last_verified: 2026-12-14
depends_on: []
---

## Business Purpose
Registers the push token so AppsFlyer can send silent pushes and record uninstalls, attributed to the original media source.

> TODO: enrich from product specs — provide a Notion database URL and re-run Phase 4 to fill this automatically.

---

## Trigger
iOS: the app forwards the APNs token from the engine's "application registered for remote notifications" event to "Set AppsFlyerSDK Remote Notifications Token". Android: the app declares `com.appsflyer.FirebaseMessagingServiceListener` in its manifest (per `docs/API.md`); no API call.

---

## Call Chain
Paths in brackets are relative to `AppsFlyerSDK/Source/AppsFlyerSDK/`; `file:symbol` names the function.

```
UAppsFlyerSDKBlueprint::setRemoteNotificationsToken(const TArray<uint8>&)
    [Private/AppsFlyerSDKBlueprint.cpp:setRemoteNotificationsToken]
  iOS     → NSData from bytes → dispatch_async(main) → [[AppsFlyerLib shared] registerUninstall:]
  Android → return (no-op)
```

---

## Files
| File | Role |
|------|------|
| `AppsFlyerSDK/Source/AppsFlyerSDK/Public/AppsFlyerSDKBlueprint.h` | Declaration |
| `AppsFlyerSDK/Source/AppsFlyerSDK/Private/AppsFlyerSDKBlueprint.cpp` | Implementation |
| `docs/API.md` | iOS (`PlatformGameInstance`, remote notification support) and Android (FCM service) setup |

---

## Input / Output
| | |
|--|--|
| **Input** | APNs device token bytes. |
| **Output** | None. |

---

## Tests
No automated tests exist in this repository and there is no CI build.

---

## Known Limitations
- iOS requires an engine built with remote notification support (`docs/API.md` points to building UE from source).
- On Android the plugin does not add the FCM service or the Firebase dependency; the app must do it.

---

## Dependencies
```mermaid
flowchart LR
    F020["F-020 · Uninstall Measurement (push token)"]:::measurement
    classDef measurement fill:#E8590C,color:#fff
```

No dependencies: iOS passes the APNs token straight to `AppsFlyerLib`; Android needs no plugin code (the SDK's FCM service is declared in the app manifest).
