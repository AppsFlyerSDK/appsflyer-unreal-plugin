---
id: F-002
name: Plugin Project Settings
type: sdkCore
platform: both
status: active
last_verified: 2026-12-14
depends_on: []
---

## Business Purpose
Lets integrators configure the plugin without code under Project Settings → Plugins → AppsFlyer SDK, persisted in `DefaultEngine.ini`. Removing it would force every app to hard-code keys and flags in C++.

> TODO: enrich from product specs — provide a Notion database URL and re-run Phase 4 to fill this automatically.

---

## Trigger
Registered in the editor when the module starts (`StartupModule`); values are read at runtime with `GetDefault<UAppsFlyerSDKSettings>()` by `configure()` and `start()`.

---

## Call Chain
Paths in brackets are relative to `AppsFlyerSDK/Source/AppsFlyerSDK/`; `file:symbol` names the function.

```
FAppsFlyerSDK::StartupModule()                                 [Private/AppsFlyerSDK.cpp]
  → ISettingsModule::RegisterSettings("Project", "Plugins", "AppsFlyer SDK", ..., GetMutableDefault<UAppsFlyerSDKSettings>())
UAppsFlyerSDKSettings (UCLASS config=Engine, defaultconfig)    [Public/AppsFlyerSDKSettings.h]
  defaults in constructor                                       [Private/AppsFlyerSDKSettings.cpp]
  persisted as [/Script/AppsFlyerSDK.AppsFlyerSDKSettings] in Config/DefaultEngine.ini
```

---

## Files
| File | Role |
|------|------|
| `AppsFlyerSDK/Source/AppsFlyerSDK/Public/AppsFlyerSDKSettings.h` | Setting properties and editor display names |
| `AppsFlyerSDK/Source/AppsFlyerSDK/Private/AppsFlyerSDKSettings.cpp` | Defaults (`bEnableAutoStart = true`, everything else false/empty) |
| `AppsFlyerSDK/Source/AppsFlyerSDK/Private/AppsFlyerSDK.cpp` | Registers the settings page |
| `UE_5.1_Demo/Demo/Config/DefaultEngine.ini` | Example configuration used by the demo |

---

## Input / Output
| | |
|--|--|
| **Input** | Editor UI / `DefaultEngine.ini`: `appsFlyerDevKey`, `appsFlyerDevKeyIOS`, `appleAppID`, `bIsDebug`, `currencyCode` (iOS), `bDisableSKAdNetwork` (iOS), `bEnableAutoStart` (default true), `bEnableTCFDataCollection`, `bDisableAppSetId` (Android). |
| **Output** | Values read by F-001 and F-004. |

---

## Tests
No automated tests exist in this repository and there is no CI build.

---

## Known Limitations
- `docs/BasicIntegration.md` does not document `appsFlyerDevKeyIOS` or `bDisableAppSetId`.
- Settings are read once at module startup (F-001); changing them at runtime has no effect except `appsFlyerDevKey`/`bIsDebug`, which Android `start()` re-reads.
- The dev key is stored in plain text in `DefaultEngine.ini` and shipped in the build (normal for AppsFlyer dev keys, but worth knowing).

---

## Dependencies
```mermaid
flowchart LR
    F002["F-002 · Plugin Project Settings"]:::sdkCore
    classDef sdkCore fill:#4C6EF5,color:#fff
```

No dependencies: Settings are plain config data; `configure()` (F-001) and `start()` (F-004) read them, not the other way round.
