---
id: F-014
name: Legacy GDPR Consent (deprecated)
type: privacyAndIdentity
platform: both
status: deprecated
last_verified: 2026-12-14
depends_on: [F-003]
---

## Business Purpose
Pre-DMA consent API kept for backwards compatibility. Replaced by `SetConsentData` (F-013).

> TODO: enrich from product specs — provide a Notion database URL and re-run Phase 4 to fill this automatically.

---

## Trigger
App calls the deprecated Blueprint nodes "AppsFlyerConsent For *GDPR* User" / "AppsFlyerConsent For *Non GDPR* User".

---

## Call Chain
Paths in brackets are relative to `AppsFlyerSDK/Source/AppsFlyerSDK/`; `file:symbol` names the function.

```
UAppsFlyerSDKBlueprint::SetConsentForGDPRUser(bool dataUsage, bool adsPersonalization)
UAppsFlyerSDKBlueprint::SetConsentForNonGDPRUser()                [Private/AppsFlyerSDKBlueprint.cpp]
  Android → GameActivity.afSetConsentData(isGDPR, a, b)
          → AppsFlyerConsent.forGDPRUser(a, b) | AppsFlyerConsent.forNonGDPRUser() → AppsFlyerLib.setConsentData
  iOS     → [[AppsFlyerConsent alloc] initForGDPRUserWithHasConsentForDataUsage:... | initWithNonGDPRUser]
          → [[AppsFlyerLib shared] setConsentData:]   (called on the calling thread, no main-queue dispatch)
```

---

## Files
| File | Role |
|------|------|
| `AppsFlyerSDK/Source/AppsFlyerSDK/Public/AppsFlyerSDKBlueprint.h` | Declarations with `DeprecatedFunction` meta |
| `AppsFlyerSDK/Source/AppsFlyerSDK/Private/AppsFlyerSDKBlueprint.cpp` | Implementation |
| `AppsFlyerSDK/Source/AppsFlyerSDK/AppsFlyer_UPL_Android.xml` | `afSetConsentData` |

---

## Input / Output
| | |
|--|--|
| **Input** | GDPR flag implied by the method; two booleans for GDPR users. |
| **Output** | None. |

---

## Tests
No automated tests exist in this repository and there is no CI build.

---

## Known Limitations
- Deprecated in Blueprint (`DeprecationMessage = "Use SetConsentData instead"`) but still compiled and callable from C++ without a warning.
- Cannot express ad-storage consent.
- Unlike every other iOS call, these do not dispatch to the main queue.

---

## Dependencies
```mermaid
flowchart LR
    F014["F-014 · Legacy GDPR Consent (deprecated)"]:::privacyAndIdentity
    F003["F-003 · Android JNI to GameActivity Bridge (UPL)"]:::sdkCore
    F014 -->|"Android call goes through"| F003
    classDef sdkCore fill:#4C6EF5,color:#fff
    classDef privacyAndIdentity fill:#12B886,color:#fff
```
