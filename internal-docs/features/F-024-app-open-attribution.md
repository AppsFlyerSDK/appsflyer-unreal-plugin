---
id: F-024
name: App Open Attribution (direct deep linking)
type: deepLinking
platform: both
status: active
last_verified: 2026-12-14
depends_on: [F-001, F-004, F-005, F-025]
---

## Business Purpose
Intended to deliver deep-link data when an already-installed app is opened from a OneLink, so the game can route the user to content. `docs/deeplink.md` documents it through `OnAppOpenAttribution`.

> TODO: enrich from product specs — provide a Notion database URL and re-run Phase 4 to fill this automatically.

---

## Trigger
An app open from a deep link (URI scheme on Android/iOS; Universal Link / App Link).

---

## Call Chain
Paths in brackets are relative to `AppsFlyerSDK/Source/AppsFlyerSDK/`; `file:symbol` names the function.

```
Android: ..._onAppOpenAttributionNative(env, obj, Map)    → {} (empty stub)   [Private/AppsFlyerSDKBlueprint.cpp]
         ..._onAttributionFailureNative(env, obj, jobject) → {} (empty stub)
iOS: UE4AFSDKDelegate -onAppOpenAttribution: → onAppOpenAttribution(NSDictionary*)
       → TMap → FIOSAsyncTask → OnConversionDataReceived.Broadcast(...)   (not OnAppOpenAttribution)
     -onAppOpenAttributionFailure: → onAppOpenAttributionFailure → NSLog only
UAppsFlyerSDKCallbacks::OnAppOpenAttribution / OnAppOpenAttributionFailure: declared, never broadcast
```

---

## Files
| File | Role |
|------|------|
| `AppsFlyerSDK/Source/AppsFlyerSDK/Private/AppsFlyerSDKBlueprint.cpp` | Android stubs and iOS `onAppOpenAttribution` |
| `AppsFlyerSDK/Source/AppsFlyerSDK/Private/IOS/UE4AFSDKDelegate.mm` | iOS delegate |
| `AppsFlyerSDK/Source/AppsFlyerSDK/Public/AppsFlyerSDKCallbacks.h` | `OnAppOpenAttribution(FString)`, `OnAppOpenAttributionFailure(FString)` |
| `docs/deeplink.md` | Documents direct deep linking through `onAppOpenAttribution` |

---

## Input / Output
| | |
|--|--|
| **Input** | Native app-open attribution map. |
| **Output** | Android: nothing. iOS: the data arrives on `OnConversionDataReceived`, indistinguishable from install conversion data. |

---

## Tests
No automated tests exist in this repository and there is no CI build.

---

## Known Limitations
- **Bug:** `OnAppOpenAttribution` is never broadcast on either platform, contrary to `docs/deeplink.md`.
- **Bug:** on iOS, app-open attribution is broadcast on `OnConversionDataReceived`, so apps can mistake a deep-link open for install conversion data. The iOS path also skips the `NSNull` replacement done for conversion data.
- `OnAppOpenAttribution` is typed `FString` while the data is a map; fixing the bug needs a signature change (breaking for bound Blueprints).
- No Unified Deep Linking API.

---

## Dependencies
```mermaid
flowchart LR
    F024["F-024 · App Open Attribution (direct deep linking)"]:::deepLinking
    F001["F-001 · SDK Initialization (configure at module startup)"]:::sdkCore
    F004["F-004 · SDK Start (auto-start and manual start)"]:::sdkCore
    F005["F-005 · Callbacks Component and Game-Thread Dispatch"]:::sdkCore
    F025["F-025 · iOS URL Open Handling"]:::deepLinking
    F024 -->|"iOS delegate installed by"| F001
    F024 -->|"Android listener created by"| F004
    F024 -->|"intended delivery through"| F005
    F024 -->|"iOS links reach the SDK through"| F025
    classDef sdkCore fill:#4C6EF5,color:#fff
    classDef deepLinking fill:#E64980,color:#fff
```
