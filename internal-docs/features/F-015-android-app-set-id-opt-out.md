---
id: F-015
name: Android App Set ID Opt-Out
type: privacyAndIdentity
platform: android
status: active
last_verified: 2026-12-14
depends_on: [F-001, F-002, F-003]
---

## Business Purpose
Stops the Android SDK from collecting the App Set ID, for apps that must not use it or do not ship `play-services-appset`.

> TODO: enrich from product specs — provide a Notion database URL and re-run Phase 4 to fill this automatically.

---

## Trigger
`bDisableAppSetId` setting ("Disable AppSetId collection (Android only)"), applied once in `configure()` before auto-start. Added in 6.17.5.

---

## Call Chain
Paths in brackets are relative to `AppsFlyerSDK/Source/AppsFlyerSDK/`; `file:symbol` names the function.

```
configure() → if bDisableAppSetId: GameActivity.afDisableAppSetId() → AppsFlyerLib.disableAppSetId()
```

---

## Files
| File | Role |
|------|------|
| `AppsFlyerSDK/Source/AppsFlyerSDK/Public/AppsFlyerSDKSettings.h` | `bDisableAppSetId` |
| `AppsFlyerSDK/Source/AppsFlyerSDK/Private/AppsFlyerSDKBlueprint.cpp` | `configure()` |
| `AppsFlyerSDK/Source/AppsFlyerSDK/AppsFlyer_UPL_Android.xml` | `afDisableAppSetId` |

---

## Input / Output
| | |
|--|--|
| **Input** | Setting flag. |
| **Output** | SDK skips App Set ID collection. |

---

## Tests
No automated tests exist in this repository and there is no CI build.

---

## Known Limitations
- `RELEASENOTES.md` 6.17.5 lists it as a `disableAppSetId()` API, but it exists only as a setting; there is no Blueprint function.
- Not documented in `docs/BasicIntegration.md` or `docs/API.md`.

---

## Dependencies
```mermaid
flowchart LR
    F015["F-015 · Android App Set ID Opt-Out"]:::privacyAndIdentity
    F001["F-001 · SDK Initialization (configure at module startup)"]:::sdkCore
    F002["F-002 · Plugin Project Settings"]:::sdkCore
    F003["F-003 · Android JNI to GameActivity Bridge (UPL)"]:::sdkCore
    F015 -->|"applied during"| F001
    F015 -->|"flag read from"| F002
    F015 -->|"call goes through"| F003
    classDef sdkCore fill:#4C6EF5,color:#fff
    classDef privacyAndIdentity fill:#12B886,color:#fff
```
