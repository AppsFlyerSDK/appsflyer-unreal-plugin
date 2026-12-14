---
id: F-009
name: AppsFlyer UID
type: privacyAndIdentity
platform: both
status: active
last_verified: 2026-12-14
depends_on: [F-003]
---

## Business Purpose
Returns the AppsFlyer device ID so the app can send it to its backend for server-to-server events and reporting joins.

> TODO: enrich from product specs — provide a Notion database URL and re-run Phase 4 to fill this automatically.

---

## Trigger
Any time; synchronous return.

---

## Call Chain
Paths in brackets are relative to `AppsFlyerSDK/Source/AppsFlyerSDK/`; `file:symbol` names the function.

```
UAppsFlyerSDKBlueprint::getAppsFlyerUID() → FString   ("AppsFlyerSDK unique id")
    [Private/AppsFlyerSDKBlueprint.cpp:getAppsFlyerUID]
  Android → FJavaWrapper::CallObjectMethod(GameActivity.afGetAppsFlyerUID) → AppsFlyerLib.getAppsFlyerUID(this)
  iOS     → [[AppsFlyerLib shared] getAppsFlyerUID]   (called directly on the calling thread)
  other   → "Wrong platform!"
```

---

## Files
| File | Role |
|------|------|
| `AppsFlyerSDK/Source/AppsFlyerSDK/Public/AppsFlyerSDKBlueprint.h` | Declaration |
| `AppsFlyerSDK/Source/AppsFlyerSDK/Private/AppsFlyerSDKBlueprint.cpp` | Implementation |
| `AppsFlyerSDK/Source/AppsFlyerSDK/AppsFlyer_UPL_Android.xml` | `afGetAppsFlyerUID` |

---

## Input / Output
| | |
|--|--|
| **Input** | None. |
| **Output** | `FString` UID. Android returns `"Undefined"` if no `JNIEnv`; other platforms return `"Wrong platform!"`. |

---

## Tests
No automated tests exist in this repository and there is no CI build.

---

## Known Limitations
- Android does not null-check the returned `jstring` before `GetStringUTFChars`; a null UID would crash.
- The Blueprint node is `BlueprintCallable` (has exec pins) although it is a pure getter.

---

## Dependencies
```mermaid
flowchart LR
    F009["F-009 · AppsFlyer UID"]:::privacyAndIdentity
    F003["F-003 · Android JNI to GameActivity Bridge (UPL)"]:::sdkCore
    F009 -->|"Android call goes through"| F003
    classDef sdkCore fill:#4C6EF5,color:#fff
    classDef privacyAndIdentity fill:#12B886,color:#fff
```
