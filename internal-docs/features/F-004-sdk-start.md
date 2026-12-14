---
id: F-004
name: SDK Start (auto-start and manual start)
type: sdkCore
platform: both
status: active
last_verified: 2026-12-14
depends_on: [F-001, F-002, F-003]
---

## Business Purpose
Sends the launch/session to AppsFlyer, which is what produces installs, sessions and conversion data. Manual start lets apps set consent, CUID, ATT wait or additional data before the first launch.

> TODO: enrich from product specs — provide a Notion database URL and re-run Phase 4 to fill this automatically.

---

## Trigger
Auto-start (default): inside `configure()` at module startup. Manual: when the app calls the `AppsFlyerSDK start` Blueprint node / `UAppsFlyerSDKBlueprint::start()`. On iOS each start also registers a `UIApplicationWillEnterForegroundNotification` observer that calls `start` again on every foreground.

---

## Call Chain
Paths in brackets are relative to `AppsFlyerSDK/Source/AppsFlyerSDK/`; `file:symbol` names the function.

```
Auto:   configure() → (Android) GameActivity.afStart(devKey, isDebug) | (iOS) [[AppsFlyerLib shared] start] + foreground observer
Manual: UAppsFlyerSDKBlueprint::start()                               [Private/AppsFlyerSDKBlueprint.cpp:start]
  Android → FJavaWrapper::FindMethod("afStart", "(Ljava/lang/String;Z)V") → CallVoidMethod(appsFlyerDevKey, bIsDebug)
    → GameActivity.afStart(key, isDebug)                               [AppsFlyer_UPL_Android.xml]
      → AppsFlyerLib.setDebugLog(isDebug)
      → AppsFlyerLib.init(key, new AppsFlyer2dXConversionCallback(), this).start(this)
  iOS → dispatch_async(main) → [[AppsFlyerLib shared] start]
      → static observer: UIApplicationWillEnterForegroundNotification → [[AppsFlyerLib shared] start]
```

---

## Files
| File | Role |
|------|------|
| `AppsFlyerSDK/Source/AppsFlyerSDK/Private/AppsFlyerSDKBlueprint.cpp` | `configure()` auto-start branch and `start()` |
| `AppsFlyerSDK/Source/AppsFlyerSDK/AppsFlyer_UPL_Android.xml` | `afStart` (init + start); unused `afStartLaunch` |
| `AppsFlyerSDK/Source/AppsFlyerSDK/Public/AppsFlyerSDKSettings.h` | `bEnableAutoStart` |

---

## Input / Output
| | |
|--|--|
| **Input** | None (dev key and debug flag come from settings). |
| **Output** | Launch request sent by the native SDK. Results arrive only through conversion callbacks (F-023). |

---

## Tests
No automated tests exist in this repository and there is no CI build. The demo relies on auto-start.

---

## Known Limitations
- Android `afStart` calls `init()` every time, so a manual `start()` re-initialises the SDK and replaces the conversion listener; with auto-start on, a manual `start()` initialises twice.
- On Android the dev key is read from settings at call time; on iOS it was set once in `configure()` and `start()` does not re-apply it.
- On iOS, auto-start registers its foreground observer without the `static` guard used by `start()`; enabling auto-start and also calling `start()` registers two observers, so `start` runs twice per foreground.
- Android relies on the SDK's own lifecycle tracking for later sessions; there is no foreground hook in the plugin.
- `docs/API.md` says manual-start apps should call `start` on every foreground transition; on iOS the plugin already does that after the first manual `start()`.

---

## Dependencies
```mermaid
flowchart LR
    F004["F-004 · SDK Start (auto-start and manual start)"]:::sdkCore
    F001["F-001 · SDK Initialization (configure at module startup)"]:::sdkCore
    F002["F-002 · Plugin Project Settings"]:::sdkCore
    F003["F-003 · Android JNI to GameActivity Bridge (UPL)"]:::sdkCore
    F004 -->|"configured and auto-started by"| F001
    F004 -->|"reads dev key / debug / auto-start from"| F002
    F004 -->|"Android start goes through"| F003
    classDef sdkCore fill:#4C6EF5,color:#fff
```
