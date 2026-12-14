---
id: F-017
name: Ad Revenue Logging
type: measurement
platform: both
status: active
last_verified: 2026-12-14
depends_on: [F-003]
---

## Business Purpose
Reports impression-level ad revenue from mediation networks so AppsFlyer can attribute ad monetisation (ROAS) to acquisition sources. Added in 6.17.9.

> TODO: enrich from product specs — provide a Notion database URL and re-run Phase 4 to fill this automatically.

---

## Trigger
App calls "Log Ad Revenue" / `UAppsFlyerSDKBlueprint::logAdRevenue` on each paid impression.

---

## Call Chain
Paths in brackets are relative to `AppsFlyerSDK/Source/AppsFlyerSDK/`; `file:symbol` names the function.

```
UAppsFlyerSDKBlueprint::logAdRevenue(const FAFAdRevenueData&, const TMap<FString,FString>&)
    [Private/AppsFlyerSDKBlueprint.cpp:logAdRevenue]
  Android → MediationNetworkToAndroidString(EAFMediationNetwork) → e.g. "googleadmob", "customMediation"
          → GameActivity.afLogAdRevenue(monetization, mediationName, currency, revenue, map)   [AppsFlyer_UPL_Android.xml]
            → loop MediationNetwork.values() matching getValue(), default CUSTOM_MEDIATION
            → AppsFlyerLib.logAdRevenue(new AFAdRevenueData(...), additionalParameters)
  iOS     → dispatch_async(main) → (AppsFlyerAdRevenueMediationNetworkType)((int)MediationNetwork + 1)
          → [[AFAdRevenueData alloc] initWithMonetizationNetwork:mediationNetwork:currencyIso4217Code:eventRevenue:]
          → [[AppsFlyerLib shared] logAdRevenue:additionalParameters:]
```

---

## Files
| File | Role |
|------|------|
| `AppsFlyerSDK/Source/AppsFlyerSDK/Public/AppsFlyerSDKBlueprint.h` | `EAFMediationNetwork` (14 values), `FAFAdRevenueData`, declaration |
| `AppsFlyerSDK/Source/AppsFlyerSDK/Private/AppsFlyerSDKBlueprint.cpp` | Implementation and `MediationNetworkToAndroidString` |
| `AppsFlyerSDK/Source/AppsFlyerSDK/AppsFlyer_UPL_Android.xml` | `afLogAdRevenue` |
| `UE_5.1_Demo/Demo/Source/Demo/AppsFlyerHUDActor.cpp` | Demo call in `BeginPlay` |

---

## Input / Output
| | |
|--|--|
| **Input** | `MonetizationNetwork`, `MediationNetwork` (default `Custom`), `CurrencyIso4217Code`, `EventRevenue` (double), optional string map. |
| **Output** | None. |

---

## Tests
No automated tests exist in this repository and there is no CI build. `UE_5.1_Demo/Demo/Source/Demo/AppsFlyerHUDActor.cpp` logs one impression.

---

## Known Limitations
- iOS maps the enum by `ordinal + 1`. This matches `AppsFlyerAdRevenueMediationNetworkType` (GoogleAdMob = 1 … DirectMonetization = 14) in the bundled `AFAdRevenueData.h` today, but reordering or inserting a value in `EAFMediationNetwork` silently sends the wrong network on iOS.
- Android maps through `MediationNetwork.getValue()` strings and silently falls back to `CUSTOM_MEDIATION` on a mismatch.
- Additional parameters are strings only.
- The UPL uses fully qualified `com.appsflyer.MediationNetwork` / `com.appsflyer.AFAdRevenueData`; in Android SDK 7.x these classes moved to `com.appsflyer.share`, so an SDK major bump breaks the Java compile.

---

## Dependencies
```mermaid
flowchart LR
    F017["F-017 · Ad Revenue Logging"]:::measurement
    F003["F-003 · Android JNI to GameActivity Bridge (UPL)"]:::sdkCore
    F017 -->|"Android call goes through"| F003
    classDef sdkCore fill:#4C6EF5,color:#fff
    classDef measurement fill:#E8590C,color:#fff
```
