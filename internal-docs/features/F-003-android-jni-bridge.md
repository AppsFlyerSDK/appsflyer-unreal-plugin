---
id: F-003
name: Android JNI to GameActivity Bridge (UPL)
type: sdkCore
platform: android
status: active
last_verified: 2026-12-14
depends_on: [F-027]
---

## Business Purpose
The only path from Unreal C++ to the Android AppsFlyer SDK: Java methods are injected into the engine's `GameActivity` via UPL and called through JNI. Every Android feature breaks without it.

> TODO: enrich from product specs — provide a Notion database URL and re-run Phase 4 to fill this automatically.

---

## Trigger
Every Android API call. The C++ side looks the Java method up by name and JNI signature on each call and invokes it on `FJavaWrapper::GameActivityThis`, synchronously on the calling (normally game) thread.

---

## Call Chain
Paths in brackets are relative to `AppsFlyerSDK/Source/AppsFlyerSDK/`; `file:symbol` names the function.

```
UAppsFlyerSDKBlueprint::<api>()                                 [Private/AppsFlyerSDKBlueprint.cpp]
  → JNIEnv* env = FAndroidApplication::GetJavaEnv()
  → FJavaWrapper::FindMethod(env, FJavaWrapper::GameActivityClassID, "af<Name>", "<JNI signature>", false)
  → FJavaWrapper::CallVoidMethod / CallObjectMethod(env, FJavaWrapper::GameActivityThis, ...)
    → GameActivity.af<Name>(...)       (injected by <gameActivityClassAdditions>)   [AppsFlyer_UPL_Android.xml]
      → AppsFlyerLib.getInstance().<sdkMethod>(...)   (com.appsflyer:af-android-sdk, Maven)

Injected methods: afStart, afSetCustomerUserId, afStartLaunch (unused), afLogEvent, afLogAdRevenue,
afGetAppsFlyerUID, afSetAdditionalData, afSetPluginInfo, afEnableTCFDataCollection, afDisableAppSetId,
afSetConsentData (legacy), appsflyer_set_consent_v2
```

---

## Files
| File | Role |
|------|------|
| `AppsFlyerSDK/Source/AppsFlyerSDK/AppsFlyer_UPL_Android.xml` | `<gameActivityImportAdditions>` / `<gameActivityClassAdditions>`: Java methods on `GameActivity` |
| `AppsFlyerSDK/Source/AppsFlyerSDK/Private/AppsFlyerSDKBlueprint.cpp` | JNI call sites under `#if PLATFORM_ANDROID` |
| `AppsFlyerSDK/Source/AppsFlyerSDK/AppsFlyerSDK.Build.cs` | Adds `AndroidPlugin` receipt property pointing at the UPL file and the `Launch` include path for JNI |

---

## Input / Output
| | |
|--|--|
| **Input** | C++ `FString` / `TMap<FString, FString>` / `bool` / `double` converted to `jstring`, `java.util.HashMap`, `jboolean`, `jdouble`, `java.lang.Boolean`. |
| **Output** | Synchronous Java call; only `afGetAppsFlyerUID` returns a value. No error reporting back to C++. |

---

## Tests
No automated tests exist in this repository and there is no CI build.

---

## Known Limitations
- JNI signatures are string literals in C++ that must match the Java in the UPL file; a mismatch is only found at runtime (`FindMethod` with `false` does not assert). Only `SetConsentData` checks for a null method ID.
- Local references are not released in `logEvent`, `setAdditionalData` and `logAdRevenue` (per-entry `NewStringUTF`, the `HashMap`, the `FindClass` result) and in `setCustomerUserId` / `start`. The game thread is a native thread attached to the JVM, so these accumulate for the life of the thread.
- `afStartLaunch` is injected but never called from C++.
- Methods run on the caller's thread; the plugin does no thread hopping on Android.
- PR #57 plans to replace this with a Kotlin AAR and `executeRpcBlocking` over JNI (Phase 2).

---

## Dependencies
```mermaid
flowchart LR
    F003["F-003 · Android JNI to GameActivity Bridge (UPL)"]:::sdkCore
    F027["F-027 · Android Gradle Dependencies and Manifest (UPL)"]:::buildAndPackaging
    F003 -->|"Java code and SDK dependency injected by"| F027
    classDef sdkCore fill:#4C6EF5,color:#fff
    classDef buildAndPackaging fill:#7048E8,color:#fff
```
