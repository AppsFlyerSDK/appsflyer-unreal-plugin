---
id: F-007
name: Debug Logging
type: sdkCore
platform: both
status: active
last_verified: 2026-12-14
depends_on: [F-001, F-002]
---

## Business Purpose
Enables verbose native SDK logging so integrators and support can see launches, events and errors in logcat / the Xcode console.

> TODO: enrich from product specs — provide a Notion database URL and re-run Phase 4 to fill this automatically.

---

## Trigger
`bIsDebug` setting. iOS: applied in `configure()`. Android: passed to `afStart`, so it takes effect at auto-start or manual `start()`.

---

## Call Chain
Paths in brackets are relative to `AppsFlyerSDK/Source/AppsFlyerSDK/`; `file:symbol` names the function.

```
Android: configure()/start() → GameActivity.afStart(key, isDebug) → AppsFlyerLib.setDebugLog(isDebug)
iOS:     configure() → [AppsFlyerLib shared].isDebug = bIsDebug
Plugin logs: LogAppsFlyerSDK (module), LogAppsFlyerSDKBlueprint (API), declared in Public/AppsFlyerSDK.h and Public/AppsFlyerSDKBlueprint.h
```

---

## Files
| File | Role |
|------|------|
| `AppsFlyerSDK/Source/AppsFlyerSDK/Public/AppsFlyerSDKSettings.h` | `bIsDebug` |
| `AppsFlyerSDK/Source/AppsFlyerSDK/Private/AppsFlyerSDKBlueprint.cpp` | `configure()`, `start()` |
| `AppsFlyerSDK/Source/AppsFlyerSDK/AppsFlyer_UPL_Android.xml` | `afStart` → `setDebugLog` |

---

## Input / Output
| | |
|--|--|
| **Input** | `bIsDebug`. |
| **Output** | Native SDK verbose logs. |

---

## Tests
No automated tests exist in this repository and there is no CI build.

---

## Known Limitations
- There is no runtime Blueprint API to toggle debug logging.
- On Android, if auto-start is off, debug logging is not enabled until `start()` is called, so pre-start calls (consent, CUID) are not logged by the SDK.

---

## Dependencies
```mermaid
flowchart LR
    F007["F-007 · Debug Logging"]:::sdkCore
    F001["F-001 · SDK Initialization (configure at module startup)"]:::sdkCore
    F002["F-002 · Plugin Project Settings"]:::sdkCore
    F007 -->|"applied by"| F001
    F007 -->|"flag read from"| F002
    classDef sdkCore fill:#4C6EF5,color:#fff
```
