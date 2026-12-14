---
id: F-018
name: Additional Custom Data
type: measurement
platform: both
status: active
last_verified: 2026-12-14
depends_on: [F-003]
---

## Business Purpose
Adds custom key/value pairs to the install and event payloads so they appear in raw-data reports.

> TODO: enrich from product specs — provide a Notion database URL and re-run Phase 4 to fill this automatically.

---

## Trigger
Any time; to include the data in the install, call before the first `start()` (auto-start off).

---

## Call Chain
Paths in brackets are relative to `AppsFlyerSDK/Source/AppsFlyerSDK/`; `file:symbol` names the function.

```
UAppsFlyerSDKBlueprint::setAdditionalData(TMap<FString,FString>)   ("AppsFlyerSDK add custom data to events in the payload")
    [Private/AppsFlyerSDKBlueprint.cpp:setAdditionalData]
  Android → HashMap → GameActivity.afSetAdditionalData(map) → AppsFlyerLib.setAdditionalData(map)
  iOS     → dispatch_async(main) → NSMutableDictionary → [[AppsFlyerLib shared] setAdditionalData:]
```

---

## Files
| File | Role |
|------|------|
| `AppsFlyerSDK/Source/AppsFlyerSDK/Public/AppsFlyerSDKBlueprint.h` | Declaration |
| `AppsFlyerSDK/Source/AppsFlyerSDK/Private/AppsFlyerSDKBlueprint.cpp` | Implementation |
| `AppsFlyerSDK/Source/AppsFlyerSDK/AppsFlyer_UPL_Android.xml` | `afSetAdditionalData` |

---

## Input / Output
| | |
|--|--|
| **Input** | String→string map. |
| **Output** | None. |

---

## Tests
No automated tests exist in this repository and there is no CI build.

---

## Known Limitations
- String values only.
- Android leaks JNI local references per entry (see F-003).

---

## Dependencies
```mermaid
flowchart LR
    F018["F-018 · Additional Custom Data"]:::measurement
    F003["F-003 · Android JNI to GameActivity Bridge (UPL)"]:::sdkCore
    F018 -->|"Android call goes through"| F003
    classDef sdkCore fill:#4C6EF5,color:#fff
    classDef measurement fill:#E8590C,color:#fff
```
