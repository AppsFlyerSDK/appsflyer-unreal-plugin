---
id: F-022
name: Validate and Log In-App Purchase (VAL V2)
type: purchaseValidation
platform: ios
status: active
last_verified: 2026-12-14
depends_on: [F-005]
---

## Business Purpose
Validates a store transaction with AppsFlyer and logs it as a verified purchase event, so revenue reporting excludes fraudulent receipts. Added in 6.17.8.

> TODO: enrich from product specs — provide a Notion database URL and re-run Phase 4 to fill this automatically.

---

## Trigger
App calls "Validate And Log In App Purchase" after a successful transaction; the result arrives on `OnValidateAndLogInAppPurchaseComplete`.

---

## Call Chain
Paths in brackets are relative to `AppsFlyerSDK/Source/AppsFlyerSDK/`; `file:symbol` names the function.

```
UAppsFlyerSDKBlueprint::ValidateAndLogInAppPurchase(const FAFSDKPurchaseDetails&, const TMap<FString,FString>&)
    [Private/AppsFlyerSDKBlueprint.cpp:ValidateAndLogInAppPurchase]
  → empty ProductId/TransactionId → DispatchValidatePurchaseResponse(Error "productId and transactionId must be non-empty")
  !PLATFORM_IOS → DispatchValidatePurchaseResponse(Error "Platform not supported")
  iOS → copy args → dispatch_async(main)
      → [[AFSDKPurchaseDetails alloc] initWithProductId:transactionId:purchaseType:]
      → [[AppsFlyerLib shared] validateAndLogInAppPurchase:purchaseAdditionalDetails:completion:]
        completion → FAppsFlyerPurchaseResponse { Success + ResultJson (NSJSONSerialization, else %@) | Error + Error }
        → DispatchValidatePurchaseResponse → game thread → OnValidateAndLogInAppPurchaseComplete.Broadcast   (F-005)
```

---

## Files
| File | Role |
|------|------|
| `AppsFlyerSDK/Source/AppsFlyerSDK/Public/AppsFlyerSDKBlueprint.h` | `EAFPurchaseType`, `EAFValidateAndLogStatus`, `FAFSDKPurchaseDetails`, `FAppsFlyerPurchaseResponse`, declaration |
| `AppsFlyerSDK/Source/AppsFlyerSDK/Private/AppsFlyerSDKBlueprint.cpp` | Implementation, `DispatchValidatePurchaseResponse` |
| `AppsFlyerSDK/Source/AppsFlyerSDK/Public/AppsFlyerSDKCallbacks.h` | `OnValidateAndLogInAppPurchaseComplete` |
| `UE_5.1_Demo/Demo/Source/Demo/MainMenuWidget.cpp` | Demo call and handler |

---

## Input / Output
| | |
|--|--|
| **Input** | `ProductId`, `TransactionId`, `PurchaseType` (`Subscription` / `OneTimePurchase`), optional string map. |
| **Output** | One `FAppsFlyerPurchaseResponse` broadcast per call: `Status`, `ResultJson` (success), `Error` (failure). |

---

## Tests
No automated tests exist in this repository and there is no CI build. `UE_5.1_Demo/Demo/Source/Demo/MainMenuWidget.cpp` calls it and logs the response.

---

## Known Limitations
- Android always returns `Error: "Platform not supported"`, although the Android SDK 6.18 has `validateAndLogInAppPurchase`.
- Responses carry no request ID; with several purchases in flight the app cannot match responses to calls.
- Uses manual retain/release (`[PurchaseObj release]`) because the module is not ARC; copying this pattern wrongly leaks or double-frees.
- The result is lost if no `UAppsFlyerSDKCallbacks` component exists when it arrives (F-005).

---

## Dependencies
```mermaid
flowchart LR
    F022["F-022 · Validate and Log In-App Purchase (VAL V2)"]:::purchaseValidation
    F005["F-005 · Callbacks Component and Game-Thread Dispatch"]:::sdkCore
    F022 -->|"result broadcast through"| F005
    classDef sdkCore fill:#4C6EF5,color:#fff
    classDef purchaseValidation fill:#F59F00,color:#fff
```
