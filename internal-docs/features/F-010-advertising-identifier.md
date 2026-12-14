---
id: F-010
name: Advertising Identifier (IDFA)
type: privacyAndIdentity
platform: ios
status: active
last_verified: 2026-12-14
depends_on: []
---

## Business Purpose
Returns the IDFA as seen by the AppsFlyer SDK so the app can use it for its own reporting.

> TODO: enrich from product specs — provide a Notion database URL and re-run Phase 4 to fill this automatically.

---

## Trigger
Any time; synchronous return.

---

## Call Chain
Paths in brackets are relative to `AppsFlyerSDK/Source/AppsFlyerSDK/`; `file:symbol` names the function.

```
UAppsFlyerSDKBlueprint::advertisingIdentifier() → FString   ("AppsFlyerSDK advertising identifier")
    [Private/AppsFlyerSDKBlueprint.cpp:advertisingIdentifier]
  iOS     → [[AppsFlyerLib shared] advertisingIdentifier]
  Android → "" (no native call)
  other   → "Wrong platform!"
```

---

## Files
| File | Role |
|------|------|
| `AppsFlyerSDK/Source/AppsFlyerSDK/Public/AppsFlyerSDKBlueprint.h` | Declaration |
| `AppsFlyerSDK/Source/AppsFlyerSDK/Private/AppsFlyerSDKBlueprint.cpp` | Implementation |

---

## Input / Output
| | |
|--|--|
| **Input** | None. |
| **Output** | IDFA string on iOS (zeros / empty without ATT consent), empty string on Android. |

---

## Tests
No automated tests exist in this repository and there is no CI build.

---

## Known Limitations
- Android returns an empty string instead of the GAID (documented in `docs/API.md`).

---

## Dependencies
```mermaid
flowchart LR
    F010["F-010 · Advertising Identifier (IDFA)"]:::privacyAndIdentity
    classDef privacyAndIdentity fill:#12B886,color:#fff
```

No dependencies: A direct synchronous `AppsFlyerLib` getter on iOS; no other plugin feature is involved.
