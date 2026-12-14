---
id: F-006
name: Plugin Metadata Reporting (setPluginInfo)
type: sdkCore
platform: both
status: active
last_verified: 2026-12-14
depends_on: [F-001, F-003, F-028]
---

## Business Purpose
Tells AppsFlyer which plugin, plugin version and engine version produced the traffic, which support and the SDK team use to triage issues per integration.

> TODO: enrich from product specs — provide a Notion database URL and re-run Phase 4 to fill this automatically.

---

## Trigger
Inside `configure()` at module startup, before start. Android: always. iOS: only when the dev key / Apple App ID gate in `configure()` passes.

---

## Call Chain
Paths in brackets are relative to `AppsFlyerSDK/Source/AppsFlyerSDK/`; `file:symbol` names the function.

```
UAppsFlyerSDKBlueprint::configure()                        [Private/AppsFlyerSDKBlueprint.cpp:configure]
  VersionName = IPluginManager::Get().FindPlugin("AppsFlyerSDK")->GetDescriptor().VersionName   ("Unknown" if not found)
  EngineVersion = FEngineVersion::Current().ToString()
  Android → GameActivity.afSetPluginInfo(VersionName, EngineVersion)       [AppsFlyer_UPL_Android.xml]
           → AppsFlyerLib.setPluginInfo(new PluginInfo(Plugin.UNREAL, version, {"engine_version": engine}))
  iOS     → [[AppsFlyerLib shared] setPluginInfoWith:AFSDKPluginUnreal pluginVersion:... additionalParams:@{@"engine_version": ...}]
```

---

## Files
| File | Role |
|------|------|
| `AppsFlyerSDK/Source/AppsFlyerSDK/Private/AppsFlyerSDKBlueprint.cpp` | `configure()` |
| `AppsFlyerSDK/Source/AppsFlyerSDK/AppsFlyer_UPL_Android.xml` | `afSetPluginInfo` |
| `AppsFlyerSDK/AppsFlyerSDK.uplugin` | `VersionName` (source of the reported version) |

---

## Input / Output
| | |
|--|--|
| **Input** | `.uplugin` `VersionName`, engine version string. |
| **Output** | Plugin info attached to SDK requests. |

---

## Tests
No automated tests exist in this repository and there is no CI build.

---

## Known Limitations
- The reported version is whatever `VersionName` says; a release that forgets to bump the `.uplugin` mis-reports itself.
- On iOS it is skipped together with the rest of `configure()` when `appleAppID` is empty.

---

## Dependencies
```mermaid
flowchart LR
    F006["F-006 · Plugin Metadata Reporting (setPluginInfo)"]:::sdkCore
    F001["F-001 · SDK Initialization (configure at module startup)"]:::sdkCore
    F003["F-003 · Android JNI to GameActivity Bridge (UPL)"]:::sdkCore
    F028["F-028 · Plugin Descriptor, Versioning and Distribution"]:::buildAndPackaging
    F006 -->|"sent during"| F001
    F006 -->|"Android call goes through"| F003
    F006 -->|"version read from"| F028
    classDef sdkCore fill:#4C6EF5,color:#fff
    classDef buildAndPackaging fill:#7048E8,color:#fff
```
