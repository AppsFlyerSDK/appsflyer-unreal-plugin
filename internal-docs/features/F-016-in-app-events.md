---
id: F-016
name: In-App Event Logging
type: measurement
platform: both
status: active
last_verified: 2026-12-14
depends_on: [F-003]
---

## Business Purpose
Records in-app events (purchases, levels, registrations) with parameters, which drive post-install attribution, revenue reporting and partner postbacks.

> TODO: enrich from product specs — provide a Notion database URL and re-run Phase 4 to fill this automatically.

---

## Trigger
App calls "AppsFlyerSDK log event via Blueprint Map Node" / `UAppsFlyerSDKBlueprint::logEvent`.

---

## Call Chain
Paths in brackets are relative to `AppsFlyerSDK/Source/AppsFlyerSDK/`; `file:symbol` names the function.

```
UAppsFlyerSDKBlueprint::logEvent(FString eventName, TMap<FString,FString> values)
    [Private/AppsFlyerSDKBlueprint.cpp:logEvent]
  Android → new java.util.HashMap, put(key, value) for each pair (values stay String)
          → GameActivity.afLogEvent(name, map) → AppsFlyerLib.logEvent(activity, name, map)
  iOS     → dispatch_async(main) → NSMutableDictionary of NSString
          → if values["af_revenue"] is a string: NSNumberFormatter (en_US_POSIX, decimal) → NSNumber
          → [[AppsFlyerLib shared] logEvent:withValues:]
```

---

## Files
| File | Role |
|------|------|
| `AppsFlyerSDK/Source/AppsFlyerSDK/Public/AppsFlyerSDKBlueprint.h` | Declaration |
| `AppsFlyerSDK/Source/AppsFlyerSDK/Private/AppsFlyerSDKBlueprint.cpp` | Implementation |
| `AppsFlyerSDK/Source/AppsFlyerSDK/AppsFlyer_UPL_Android.xml` | `afLogEvent` |

---

## Input / Output
| | |
|--|--|
| **Input** | Event name and string→string map. |
| **Output** | None; no success/failure callback (the SDK's `logEvent` with listener is not exposed). |

---

## Tests
No automated tests exist in this repository and there is no CI build.

---

## Known Limitations
- Values are strings only; Blueprint cannot send numbers, booleans or nested objects.
- `af_revenue` is converted to a number on iOS only; Android sends it as a string. On iOS an unparseable revenue string becomes `nil` and the key is dropped.
- Android leaks JNI local references for every key/value (see F-003).

---

## Dependencies
```mermaid
flowchart LR
    F016["F-016 · In-App Event Logging"]:::measurement
    F003["F-003 · Android JNI to GameActivity Bridge (UPL)"]:::sdkCore
    F016 -->|"Android call goes through"| F003
    classDef sdkCore fill:#4C6EF5,color:#fff
    classDef measurement fill:#E8590C,color:#fff
```
