---
id: F-005
name: Callbacks Component and Game-Thread Dispatch
type: sdkCore
platform: both
status: active
last_verified: 2026-12-14
depends_on: []
---

## Business Purpose
Gives Blueprint and C++ a place to receive asynchronous SDK results (conversion data, deep links, purchase validation) on the game thread. Without it no SDK callback reaches game code.

> TODO: enrich from product specs — provide a Notion database URL and re-run Phase 4 to fill this automatically.

---

## Trigger
The app adds `UAppsFlyerSDKCallbacks` ("AppsFlyer SDKCallback") to any actor and binds its delegates. When a native callback fires, the plugin posts a task to the game thread and broadcasts to every live instance found with `TObjectIterator<UAppsFlyerSDKCallbacks>`.

---

## Call Chain
Paths in brackets are relative to `AppsFlyerSDK/Source/AppsFlyerSDK/`; `file:symbol` names the function.

```
Native callback (Android JNI thread / iOS SDK queue)
  Android → FSimpleDelegateGraphTask::CreateAndDispatchWhenReady(lambda, ..., ENamedThreads::GameThread)
  iOS     → [FIOSAsyncTask CreateTaskWithBlock:^bool{ ... }]
  Purchase validation → DispatchValidatePurchaseResponse(resp)  (anonymous namespace, game-thread task)
    → for (TObjectIterator<UAppsFlyerSDKCallbacks> Itr; Itr; ++Itr) if (IsValid(*Itr))
        Itr->On<Delegate>.Broadcast(...)                         [Public/AppsFlyerSDKCallbacks.h]
```

---

## Files
| File | Role |
|------|------|
| `AppsFlyerSDK/Source/AppsFlyerSDK/Public/AppsFlyerSDKCallbacks.h` | `UAppsFlyerSDKCallbacks` (`BlueprintSpawnableComponent`) and the five delegate types |
| `AppsFlyerSDK/Source/AppsFlyerSDK/Private/AppsFlyerSDKCallbacks.cpp` | Empty constructor |
| `AppsFlyerSDK/Source/AppsFlyerSDK/Private/AppsFlyerSDKBlueprint.cpp` | Dispatch code for each callback |
| `AppsFlyerSDK/Source/AppsFlyerSDK/Public/AppsFlyerConversionData.h` | `FAppsFlyerConversionData { TMap<FString,FString> InstallData }` |

---

## Input / Output
| | |
|--|--|
| **Input** | Native callback data. |
| **Output** | Delegates: `OnConversionDataReceived(FAppsFlyerConversionData)`, `OnConversionDataRequestFailure(FString)`, `OnAppOpenAttribution(FString)`, `OnAppOpenAttributionFailure(FString)`, `OnValidateAndLogInAppPurchaseComplete(FAppsFlyerPurchaseResponse)`. |

---

## Tests
No automated tests exist in this repository and there is no CI build. `UE_5.1_Demo/Demo/Source/Demo/MainMenuWidget.cpp` finds the component and binds `OnValidateAndLogInAppPurchaseComplete`.

---

## Known Limitations
- `TObjectIterator` walks every live `UAppsFlyerSDKCallbacks` in the process, not just the current world, so every instance (including ones in other loaded worlds) receives every broadcast. Apps with several instances get duplicate handling.
- Callbacks that fire before any component exists (e.g. conversion data on a cold start before the level spawns the actor) are lost; nothing is queued.
- `OnAppOpenAttribution` is declared with an `FString` parameter but is never broadcast anywhere (see F-024); `OnAppOpenAttributionFailure` is never broadcast either, and `OnConversionDataRequestFailure` only on Android.

---

## Dependencies
```mermaid
flowchart LR
    F005["F-005 · Callbacks Component and Game-Thread Dispatch"]:::sdkCore
    classDef sdkCore fill:#4C6EF5,color:#fff
```

No dependencies: It is the delivery mechanism other features broadcast through; it needs nothing itself.
