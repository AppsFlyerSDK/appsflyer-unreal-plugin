---
id: F-012
name: TCF Data Collection
type: privacyAndIdentity
platform: both
status: active
last_verified: 2026-12-14
depends_on: [F-001, F-002, F-003]
---

## Business Purpose
Lets the SDK read the IAB TCF consent string written by a CMP, so consent from a CMP is applied without manual mapping.

> TODO: enrich from product specs — provide a Notion database URL and re-run Phase 4 to fill this automatically.

---

## Trigger
`bEnableTCFDataCollection` setting, applied once in `configure()` before auto-start.

---

## Call Chain
Paths in brackets are relative to `AppsFlyerSDK/Source/AppsFlyerSDK/`; `file:symbol` names the function.

```
configure()                                     [Private/AppsFlyerSDKBlueprint.cpp:configure]
  Android → GameActivity.afEnableTCFDataCollection(true) → AppsFlyerLib.enableTCFDataCollection(true)
  iOS     → [[AppsFlyerLib shared] enableTCFDataCollection:YES]
```

---

## Files
| File | Role |
|------|------|
| `AppsFlyerSDK/Source/AppsFlyerSDK/Public/AppsFlyerSDKSettings.h` | `bEnableTCFDataCollection` |
| `AppsFlyerSDK/Source/AppsFlyerSDK/Private/AppsFlyerSDKBlueprint.cpp` | `configure()` |
| `AppsFlyerSDK/Source/AppsFlyerSDK/AppsFlyer_UPL_Android.xml` | `afEnableTCFDataCollection` |

---

## Input / Output
| | |
|--|--|
| **Input** | Setting flag. |
| **Output** | SDK collects TCF data from `SharedPreferences` / `NSUserDefaults`. |

---

## Tests
No automated tests exist in this repository and there is no CI build. The demo enables it.

---

## Known Limitations
- Settings-only; there is no Blueprint API, so it cannot be toggled after the CMP decides.
- Only `true` is ever sent; turning the setting off simply skips the call.

---

## Dependencies
```mermaid
flowchart LR
    F012["F-012 · TCF Data Collection"]:::privacyAndIdentity
    F001["F-001 · SDK Initialization (configure at module startup)"]:::sdkCore
    F002["F-002 · Plugin Project Settings"]:::sdkCore
    F003["F-003 · Android JNI to GameActivity Bridge (UPL)"]:::sdkCore
    F012 -->|"applied during"| F001
    F012 -->|"flag read from"| F002
    F012 -->|"Android call goes through"| F003
    classDef sdkCore fill:#4C6EF5,color:#fff
    classDef privacyAndIdentity fill:#12B886,color:#fff
```
