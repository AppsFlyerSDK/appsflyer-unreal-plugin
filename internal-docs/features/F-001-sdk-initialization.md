---
id: F-001
name: SDK Initialization (configure at module startup)
type: sdkCore
platform: both
status: active
last_verified: 2026-12-14
depends_on: [F-002, F-003, F-026]
---

## Business Purpose
Turns the values in Project Settings into a configured native AppsFlyer SDK before any game code runs, so integrators get attribution without writing code. Without it the SDK is never given a dev key, the iOS delegate and URL handler are never registered, and auto-start never happens.

> TODO: enrich from product specs — provide a Notion database URL and re-run Phase 4 to fill this automatically.

---

## Trigger
Once per process, when the engine loads the `AppsFlyerSDK` runtime module (`LoadingPhase: Default`). `FAppsFlyerSDK::StartupModule` calls `UAppsFlyerSDKBlueprint::configure()` only under `PLATFORM_ANDROID || PLATFORM_IOS`; this runs before any Blueprint `BeginPlay`.

---

## Call Chain
Paths in brackets are relative to `AppsFlyerSDK/Source/AppsFlyerSDK/`; `file:symbol` names the function.

```
FAppsFlyerSDK::StartupModule()                                   [Private/AppsFlyerSDK.cpp]
  → ISettingsModule::RegisterSettings("Project","Plugins","AppsFlyer SDK")   (F-002)
  → UAppsFlyerSDKBlueprint::configure()      (Android / iOS only)  [Private/AppsFlyerSDKBlueprint.cpp:configure]
      reads IPluginManager "AppsFlyerSDK" VersionName + FEngineVersion::Current()
      reads GetDefault<UAppsFlyerSDKSettings>()
    Android (synchronous, calling thread):
      → GameActivity.afSetPluginInfo(version, engine)                  (F-006)  [AppsFlyer_UPL_Android.xml]
      → GameActivity.afEnableTCFDataCollection(true)  if bEnableTCFDataCollection (F-012)
      → GameActivity.afDisableAppSetId()             if bDisableAppSetId         (F-015)
      → GameActivity.afStart(appsFlyerDevKey, bIsDebug) if bEnableAutoStart       (F-004)
    iOS (dispatch_async main queue; skipped entirely unless (appsFlyerDevKeyIOS or appsFlyerDevKey) and appleAppID are set):
      → [AppsFlyerLib shared].disableSKAdNetwork = bDisableSKAdNetwork            (F-021)
      → setPluginInfoWith:AFSDKPluginUnreal ...                                    (F-006)
      → appsFlyerDevKey (iOS key, falling back to the shared key), appleAppID, isDebug (F-007)
      → currencyCode if non-empty                                                  (F-019)
      → enableTCFDataCollection:YES if bEnableTCFDataCollection                    (F-012)
      → FIOSCoreDelegates::OnOpenURL.AddStatic(&OnOpenURL)                         (F-025)
      → UE4AFSDKDelegate (4 C function pointers) set as [AppsFlyerLib shared].delegate (F-023/F-024)
      → objc_msgSend(__willResolveSKRules:, 2) if the SDK responds to it           (F-021)
      → [AppsFlyerLib shared] start + UIApplicationWillEnterForegroundNotification observer if bEnableAutoStart (F-004)
```

---

## Files
| File | Role |
|------|------|
| `AppsFlyerSDK/Source/AppsFlyerSDK/Private/AppsFlyerSDK.cpp` | `StartupModule` registers settings and calls `configure()` on Android/iOS |
| `AppsFlyerSDK/Source/AppsFlyerSDK/Private/AppsFlyerSDKBlueprint.cpp` | `configure()` applies settings per platform |
| `AppsFlyerSDK/Source/AppsFlyerSDK/Public/AppsFlyerSDKBlueprint.h` | `static void configure()` (not a `UFUNCTION`; C++ only) |
| `AppsFlyerSDK/Source/AppsFlyerSDK/AppsFlyer_UPL_Android.xml` | Android `GameActivity` methods called by `configure()` |
| `AppsFlyerSDK/Source/AppsFlyerSDK/Private/IOS/UE4AFSDKDelegate.mm` | iOS delegate object installed on `AppsFlyerLib` |

---

## Input / Output
| | |
|--|--|
| **Input** | `UAppsFlyerSDKSettings` defaults (`DefaultEngine.ini`), plugin `VersionName`, engine version. |
| **Output** | Native SDK configured (and started when auto-start is on). No return value, no callback; failures are silent. |

---

## Tests
No automated tests exist in this repository and there is no CI build. The demo (`UE_5.1_Demo/Demo/Config/DefaultEngine.ini`) sets a dev key, Apple App ID, `bIsDebug` and `bEnableTCFDataCollection`, so a demo run exercises this path on a device.

---

## Known Limitations
- Android and iOS take different dev-key settings: Android always uses `appsFlyerDevKey`; iOS prefers `appsFlyerDevKeyIOS` and falls back to `appsFlyerDevKey`.
- On iOS, if `appleAppID` is empty (or both dev keys are empty) the whole block is skipped silently: no delegate, no URL handler, no plugin info, no start. A later Blueprint `start()` then calls `[AppsFlyerLib start]` on an unconfigured SDK.
- Android has no equivalent of the iOS `appleAppID` gate and calls `afStart` with an empty key if none is configured.
- `configure()` is public C++ and documented in `docs/API.md`, but calling it again re-registers `OnOpenURL`, installs a second foreground observer and re-runs `afStart` on Android.
- Editor and desktop builds never call `configure()`; every API is a no-op there.
- PR #57 adds `AppsFlyerRpcUnreal::Startup()` to `StartupModule`; this entry describes `development` before that change.

---

## Dependencies
```mermaid
flowchart LR
    F001["F-001 · SDK Initialization (configure at module startup)"]:::sdkCore
    F002["F-002 · Plugin Project Settings"]:::sdkCore
    F003["F-003 · Android JNI to GameActivity Bridge (UPL)"]:::sdkCore
    F026["F-026 · iOS Framework and Build Rules"]:::buildAndPackaging
    F001 -->|"reads dev key and flags from"| F002
    F001 -->|"Android calls go through"| F003
    F001 -->|"iOS links AppsFlyerLib from"| F026
    classDef sdkCore fill:#4C6EF5,color:#fff
    classDef buildAndPackaging fill:#7048E8,color:#fff
```
