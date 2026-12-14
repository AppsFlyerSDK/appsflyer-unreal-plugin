---
id: F-008
name: Customer User ID
type: privacyAndIdentity
platform: both
status: active
last_verified: 2026-12-14
depends_on: [F-003]
---

## Business Purpose
Associates AppsFlyer data with the app's own user ID so attribution and events can be joined with the customer's backend data.

> TODO: enrich from product specs — provide a Notion database URL and re-run Phase 4 to fill this automatically.

---

## Trigger
Any time. To attach it to the install it must be called before the first `start()`, which requires turning auto-start off (`docs/API.md`).

---

## Call Chain
Paths in brackets are relative to `AppsFlyerSDK/Source/AppsFlyerSDK/`; `file:symbol` names the function.

```
UAppsFlyerSDKBlueprint::setCustomerUserId(FString)   ("AppsFlyerSDK to set customer user id")
    [Private/AppsFlyerSDKBlueprint.cpp:setCustomerUserId]
  Android → GameActivity.afSetCustomerUserId(id) → AppsFlyerLib.setCustomerUserId(id)   [AppsFlyer_UPL_Android.xml]
  iOS     → dispatch_async(main) → [[AppsFlyerLib shared] setCustomerUserID:]
```

---

## Files
| File | Role |
|------|------|
| `AppsFlyerSDK/Source/AppsFlyerSDK/Public/AppsFlyerSDKBlueprint.h` | Declaration |
| `AppsFlyerSDK/Source/AppsFlyerSDK/Private/AppsFlyerSDKBlueprint.cpp` | Implementation |
| `AppsFlyerSDK/Source/AppsFlyerSDK/AppsFlyer_UPL_Android.xml` | `afSetCustomerUserId` |

---

## Input / Output
| | |
|--|--|
| **Input** | `customerUserId` (`FString`). |
| **Output** | None. |

---

## Tests
No automated tests exist in this repository and there is no CI build.

---

## Known Limitations
- No way to read the CUID back, and no `waitForCustomerUserId` / `setCustomerIdAndLogSession` equivalent.
- With auto-start on (the default) the install is sent before any Blueprint can set the CUID.

---

## Dependencies
```mermaid
flowchart LR
    F008["F-008 · Customer User ID"]:::privacyAndIdentity
    F003["F-003 · Android JNI to GameActivity Bridge (UPL)"]:::sdkCore
    F008 -->|"Android call goes through"| F003
    classDef sdkCore fill:#4C6EF5,color:#fff
    classDef privacyAndIdentity fill:#12B886,color:#fff
```
