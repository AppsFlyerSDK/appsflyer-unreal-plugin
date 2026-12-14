---
id: F-013
name: Manual Consent (SetConsentData)
type: privacyAndIdentity
platform: both
status: active
last_verified: 2026-12-14
depends_on: [F-003]
---

## Business Purpose
Sends GDPR / Google DMA consent collected by the app itself (without a CMP) so AppsFlyer can forward the required consent fields to partners such as Google.

> TODO: enrich from product specs — provide a Notion database URL and re-run Phase 4 to fill this automatically.

---

## Trigger
Before the first `start()` for the consent to apply to the install (auto-start off), or later when the user changes consent.

---

## Call Chain
Paths in brackets are relative to `AppsFlyerSDK/Source/AppsFlyerSDK/`; `file:symbol` names the function.

```
UAppsFlyerSDKBlueprint::SetConsentData(EAFBooleanState x4)          [Private/AppsFlyerSDKBlueprint.cpp:SetConsentData]
UAppsFlyerSDKBlueprint::SetConsentDataTOptional(TOptional<bool> x4)  (C++ only) → converts to EAFBooleanState → SetConsentData
  (WITH_EDITOR: logs the four values)
  Android → FindMethod("appsflyer_set_consent_v2", "(Ljava/lang/Boolean;x4)V") (logs an error and returns if missing)
          → ValueUnset → null, ValueTrue/False → new java.lang.Boolean
          → GameActivity.appsflyer_set_consent_v2(...) → AppsFlyerLib.setConsentData(new AppsFlyerConsent(a, b, c, d))
  iOS     → dispatch_async(main) → ValueUnset → nil, else @1/@0
          → [[AppsFlyerConsent alloc] initWithIsUserSubjectToGDPR:hasConsentForDataUsage:hasConsentForAdsPersonalization:hasConsentForAdStorage:]
          → [[AppsFlyerLib shared] setConsentData:]
```

---

## Files
| File | Role |
|------|------|
| `AppsFlyerSDK/Source/AppsFlyerSDK/Public/AppsFlyerSDKBlueprint.h` | `EAFBooleanState`, `SetConsentData`, `SetConsentDataTOptional` |
| `AppsFlyerSDK/Source/AppsFlyerSDK/Private/AppsFlyerSDKBlueprint.cpp` | Implementation |
| `AppsFlyerSDK/Source/AppsFlyerSDK/AppsFlyer_UPL_Android.xml` | `appsflyer_set_consent_v2` |
| `UE_5.1_Demo/Demo/Source/Demo/AppsFlyerHUDActor.cpp` | Demo calls both variants in `BeginPlay` |

---

## Input / Output
| | |
|--|--|
| **Input** | Four tri-state flags: `IsUserSubjectToGDPR`, `HasConsentForDataUsage`, `HasConsentForAdsPersonalization`, `HasConsentForAdStorage`. |
| **Output** | None. |

---

## Tests
No automated tests exist in this repository and there is no CI build. `UE_5.1_Demo/Demo/Source/Demo/AppsFlyerHUDActor.cpp` calls both variants.

---

## Known Limitations
- Android uses `Env->CallVoidMethod` directly instead of `FJavaWrapper::CallVoidMethod` (no exception check), unlike the other call sites.
- With auto-start on, consent can only be applied after the install request has been sent.

---

## Dependencies
```mermaid
flowchart LR
    F013["F-013 · Manual Consent (SetConsentData)"]:::privacyAndIdentity
    F003["F-003 · Android JNI to GameActivity Bridge (UPL)"]:::sdkCore
    F013 -->|"Android call goes through"| F003
    classDef sdkCore fill:#4C6EF5,color:#fff
    classDef privacyAndIdentity fill:#12B886,color:#fff
```
