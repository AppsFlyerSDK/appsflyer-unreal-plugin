---
id: F-023
name: Install Conversion Data (deferred deep linking)
type: deepLinking
platform: both
status: active
last_verified: 2026-12-14
depends_on: [F-001, F-004, F-005]
---

## Business Purpose
Delivers the install attribution (organic / non-organic, media source, campaign, deferred deep-link values) to the game so it can route new users to the right content.

> TODO: enrich from product specs — provide a Notion database URL and re-run Phase 4 to fill this automatically.

---

## Trigger
After the first launch request completes (and on later launches as the SDK decides). Delivered to `OnConversionDataReceived`; failures to `OnConversionDataRequestFailure` (Android only).

---

## Call Chain
Paths in brackets are relative to `AppsFlyerSDK/Source/AppsFlyerSDK/`; `file:symbol` names the function.

```
Android: afStart → AppsFlyerLib.init(key, new AppsFlyer2dXConversionCallback(), activity)   [AppsFlyer_UPL_Android.xml]
  AppsFlyer2dXConversionCallback (inside af-android-sdk) → native methods:
  → Java_com_appsflyer_AppsFlyer2dXConversionCallback_onInstallConversionDataLoadedNative(env, obj, Map)
      [Private/AppsFlyerSDKBlueprint.cpp]  keySet().toArray(), String.valueOf(value) → TMap<FString,FString>
      → game-thread task → OnConversionDataReceived.Broadcast(FAppsFlyerConversionData)
  → ..._onInstallConversionFailureNative(env, obj, jstring) → game-thread task → OnConversionDataRequestFailure.Broadcast(FString)
iOS: configure() → UE4AFSDKDelegate as [AppsFlyerLib shared].delegate        [Private/IOS/UE4AFSDKDelegate.mm]
  -onConversionDataSuccess: → dictionaryByReplacingNullsWithStrings → onConversionDataSuccess(NSDictionary*)
      [Private/AppsFlyerSDKBlueprint.cpp]  "%@" per value → TMap → FIOSAsyncTask → OnConversionDataReceived.Broadcast
  -onConversionDataFail: → onConversionDataFail(NSString*) → NSLog only
```

---

## Files
| File | Role |
|------|------|
| `AppsFlyerSDK/Source/AppsFlyerSDK/Private/AppsFlyerSDKBlueprint.cpp` | JNI exports and iOS C callbacks |
| `AppsFlyerSDK/Source/AppsFlyerSDK/Private/IOS/UE4AFSDKDelegate.mm` | `UE4AFSDKDelegate` forwarding to C function pointers |
| `AppsFlyerSDK/Source/AppsFlyerSDK/Private/IOS/UE4AFSDKDelegate.h` | Function-pointer properties |
| `AppsFlyerSDK/Source/AppsFlyerSDK/Public/AppsFlyerConversionData.h` | `FAppsFlyerConversionData` |
| `AppsFlyerSDK/Source/AppsFlyerSDK/Public/AppsFlyerSDKCallbacks.h` | `OnConversionDataReceived`, `OnConversionDataRequestFailure` |
| `docs/deeplink.md` | Customer setup |

---

## Input / Output
| | |
|--|--|
| **Input** | Native conversion map. |
| **Output** | `FAppsFlyerConversionData.InstallData` (`TMap<FString, FString>`), or an error string (Android). |

---

## Tests
No automated tests exist in this repository and there is no CI build.

---

## Known Limitations
- iOS conversion failures are only `NSLog`ged; `OnConversionDataRequestFailure` never fires on iOS.
- Values are flattened to strings differently: Android `String.valueOf` (null → `"null"`, nested maps → Java `toString`), iOS `%@` after replacing `NSNull` with `""`.
- The Android JNI code calls `GetMethodID` / `FindClass` inside the per-key loop and never releases local references.
- Android's callback object is created in `afStart`, so nothing is delivered until the SDK has been started (auto or manual).
- `AppsFlyer2dXConversionCallback` is an SDK class shared with the Cocos2d-x plugin; in Android SDK 7.x it moved to `com.appsflyer.share` and the JNI export names here would no longer match.
- No Unified Deep Linking (`DeepLinkListener` / `onDeepLinking`) API is exposed.

---

## Dependencies
```mermaid
flowchart LR
    F023["F-023 · Install Conversion Data (deferred deep linking)"]:::deepLinking
    F001["F-001 · SDK Initialization (configure at module startup)"]:::sdkCore
    F004["F-004 · SDK Start (auto-start and manual start)"]:::sdkCore
    F005["F-005 · Callbacks Component and Game-Thread Dispatch"]:::sdkCore
    F023 -->|"iOS delegate installed by"| F001
    F023 -->|"Android listener created by"| F004
    F023 -->|"delivered through"| F005
    classDef sdkCore fill:#4C6EF5,color:#fff
    classDef deepLinking fill:#E64980,color:#fff
```
