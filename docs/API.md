---
title: API reference
category: 5f9705393c689a065c409b23
parentDoc: 651333ca92aa30003d84d423
order: 9
hidden: true
slug: ue-api
---

# API reference (SDK 7)

The plugin exposes every AppsFlyer SDK 7 method twice, from one generated source:

- **C++**: `FAppsFlyerApi` in `Generated/AppsFlyerApi.h`;
- **Blueprint**: the `UAppsFlyerSDKLibrary` nodes, category **AppsFlyer | SDK 7**. A node is named after the SDK method, for example `logEvent`.

Both call the native AppsFlyer SDK (Android SDK and iOS `AppsFlyerLib` 7.1.0) through the AppsFlyer RPC bridge. The [full method index](#full-method-index) lists all 80 methods and their platforms.

| Related docs | |
| --- | --- |
| Setting up and starting the SDK | [Integration](BasicIntegration.md) |
| Startup order, threads, foreground, shutdown | [SDK 7 lifecycle](SDK7-Lifecycle.md) |
| OneLink and Unified Deep Linking | [Deep linking](deeplink.md) |
| Platform setup | [Android](Android.md), [iOS](iOS.md) |
| Migrating from plugin 6.x | [Migration guide](Migration-Guide.md) |
| Working sample | the demo project, `UE_5.1_Demo/Demo` |

## Table of contents

- [Calling convention](#calling-convention)
- [Results and errors](#results-and-errors)
- [Types and enums](#types-and-enums)
- [Start the SDK](#start-the-sdk)
- [Listeners](#listeners)
- [In-app events](#in-app-events)
- [Ad revenue](#ad-revenue)
- [Deep linking](#deep-linking)
- [In-app purchase validation](#in-app-purchase-validation)
- [Customer user ID and additional data](#customer-user-id-and-additional-data)
- [Consent and privacy](#consent-and-privacy)
- [Uninstall measurement](#uninstall-measurement)
- [Stop and resume](#stop-and-resume)
- [Android-only methods](#android-only-methods)
- [iOS-only methods](#ios-only-methods)
- [Full method index](#full-method-index)

## Calling convention

Add the module to your game's `Build.cs`. `Json` is needed only to pass nested values as `TSharedPtr<FJsonObject>`:

```csharp
PublicDependencyModuleNames.AddRange(new string[] { "AppsFlyerSDK" });
PrivateDependencyModuleNames.AddRange(new string[] { "Json" });
```

Every call is asynchronous. It returns at once, runs in the background (never on the game thread), and completes **once, on the game thread**.

```cpp
#include "Generated/AppsFlyerApi.h"

// Fire and forget.
FAppsFlyerApi::SetCustomerUserId(TEXT("user-42"));

// Completion as the last argument...
FAppsFlyerApi::GetAppsFlyerUID([](const FAppsFlyerStringResult& Result) {
	if (Result.bSuccess && Result.bHasValue)
	{
		UE_LOG(LogTemp, Display, TEXT("AppsFlyer UID: %s"), *Result.Value);
	}
});

// ...or on the returned task.
FAppsFlyerApi::IsStopped().Then([](const FAppsFlyerBoolResult& Result) { /* Result.Value */ });
```

- Calls can be made from any thread. They start in the order they were made.
- `Then()` on a task that has already finished still runs on a later game-thread tick, never inside `Then()`.
- Methods with several parameters take a params struct, for example `FAppsFlyerLogEventParams`. In Blueprint, use **Make** on the struct.
- An optional field has a `bHas…` toggle and is sent only when it is set. C++ setters set both: `Params.SetAdditionalParameters(Map)`.
- Some structs have a C++-only `…Json` field (`TSharedPtr<FJsonObject>`) next to a `TMap<FString, FString>`. When the `Json` field is set, it is sent instead of the map and keeps numbers, booleans and nesting.

In Blueprint, each node has an **On Complete** delegate pin. Bind a custom event to it, or leave it unconnected to fire and forget.

### Async Blueprint nodes

Four calls also have an async node (category **AppsFlyer | SDK 7 | Async**). It has **On Success** and **On Failure** exec pins, so the graph continues where the result is ready, with no custom event:

| Node | On Success / On Failure outputs |
| --- | --- |
| `init (async)` | `Result` (`FAppsFlyerResult`) |
| `start (async)` | `Result`. With **Await Response**, the node waits for the server to answer the launch request |
| `getAppsFlyerUID (async)` | `Value` (the AppsFlyer ID) and `Result`. `Value` is empty when the SDK has no ID yet (`Result.bHasValue` is false) |
| `validateAndLogInAppPurchase (async)` | `Result`. `Result.DataJson` holds the validation response |

Exactly one of the two pins fires, once, on the game thread. The node stays alive until then, also in editor utility graphs.

### Calls that wait for the server

These calls complete only when the AppsFlyer server answers, which can take a second or more:

- `validateAndLogInAppPurchase`;
- `start` and `logEvent` with `awaitResponse` set to true;
- `generateInviteLink`.

Calls run one at a time, in the order they were made, so a call made after one of these waits until the server answers. For example, `getAppsFlyerUID` made right after `logEvent` with `awaitResponse` completes only after the `logEvent`. The game thread is never blocked. See [SDK 7 lifecycle](SDK7-Lifecycle.md#2-threads-and-order).

## Results and errors

| Type | Used by | Fields |
| --- | --- | --- |
| `FAppsFlyerResult` | most methods | `bSuccess`, `DataJson` (the native `data` as JSON, `"null"` when there is none), `ErrorCode`, `ErrorMessage` |
| `FAppsFlyerStringResult` | `getAppsFlyerUID`, `getSdkVersion`, `generateInviteLink`, ... | the above, plus `Value` and `bHasValue` (false when the native side returned null) |
| `FAppsFlyerBoolResult` | `isStopped`, `isSessionReady`, ... | the above, plus `Value` |

`ErrorCode` passes through the native SDK's code, or is one of the plugin codes below.

| Code | Meaning |
| --- | --- |
| `unsupported_platform` | The method does not exist on this platform (see the index). Nothing was sent. |
| `invalid_params` | A parameter could not be sent, for example an enum value this platform does not support. |
| `native_error` | The SDK answered with an error and no code of its own. |
| `transport_error` | The call could not reach the native SDK. |
| `invalid_response`, `invalid_result` | The native SDK's answer could not be read. |
| `timeout` | The native side did not answer within 30 s. The call may still finish in the SDK. |
| `not_started` | The plugin is not loaded yet, or the engine is shutting down. |
| `shutdown` | The call was still waiting when the engine shut down. |

Numeric codes come from the native side:

| Code | Meaning |
| --- | --- |
| `400`, `404`, `422` | The SDK rejected the request: bad request, unknown method, or invalid parameters. |
| `500` | The SDK or the bridge failed while handling the call. |
| `503` | The call cannot run now: `init` was not called yet (Android), the call came from the main thread, or the native context is not ready. |

## Types and enums

All types are Blueprint types, so the same structs and enums appear in Blueprint.

| Type | Purpose |
| --- | --- |
| `FAppsFlyerInitParams` | `DevKey` (required), `AppId` (required on iOS: the App Store ID, digits only) |
| `FAppsFlyerLogEventParams` | `EventName`, `EventValues` (or `EventValuesJson` in C++), `bAwaitResponse` |
| `FAppsFlyerLogAdRevenueParams` | `MonetizationNetwork`, `MediationNetwork`, `CurrencyIso4217Code`, `Revenue`, optional `AdditionalParameters` |
| `FAppsFlyerValidateAndLogInAppPurchaseParams` | `Purchase` (type, product ID, purchase token or transaction ID), optional `AdditionalParameters` |
| `FAppsFlyerSetConsentDataParams` | `bIsUserSubjectToGDPR` and the optional DMA / GDPR consent flags |
| `FAppsFlyerGenerateInviteLinkParams` | Channel, campaign, referrer and custom parameters of a OneLink invite |
| `FAppsFlyerCallbackPayload` | What a listener callback receives (see [Listeners](#listeners)) |
| `FAppsFlyerDeepLinkResult` | A parsed deep link: `Status`, `Error`, `DeepLink` (top-level members as strings), `DeepLinkJson` |
| `FAppsFlyerResult`, `FAppsFlyerStringResult`, `FAppsFlyerBoolResult` | Completion results (see [Results and errors](#results-and-errors)) |

Every other method with more than one parameter has its own `FAppsFlyer<Method>Params` struct.

Enums:

- **`EAppsFlyerPurchaseType`**: `OneTimePurchase`, `Subscription`.
- **`EAppsFlyerMediationNetwork`**: see [Ad revenue](#ad-revenue).
- **`EAppsFlyerLogLevel`** (Android): `None`, `Error`, `Warning`, `Info`, `Debug`, `Verbose`.
- **`EAppsFlyerDeepLinkStatus`**: `Found`, `NotFound`, `Error`.

## Start the SDK

The plugin does not start the SDK: your game sends the calls, once per launch, in this order. [Integration](BasicIntegration.md) shows where to put them.

```cpp
#include "AppsFlyerRpcHelpers.h"
#include "Generated/AppsFlyerApi.h"

// 1. Listeners first, so no callback is missed.
FAppsFlyerApi::RegisterConversionListener(
	[](const FAppsFlyerCallbackPayload& Data) { /* Data.Data["af_status"] */ },
	[](const FAppsFlyerCallbackPayload& Error) { /* Error.Data["error"] */ });
FAppsFlyerApi::RegisterDeepLinkListener([](const FAppsFlyerCallbackPayload& Payload) {
	const FAppsFlyerDeepLinkResult DeepLink = UAppsFlyerRpcHelpers::ParseDeepLinkResult(Payload);
});

// 2. Settings that the SDK reads at init or sends with the first request.
FAppsFlyerApi::SetCustomerUserId(TEXT("user-42"));

// 3. init, then start on each session-ready. Register the listener after init: on iOS the SDK
//    stops the app if it is registered before init has set the dev key and the Apple app ID.
FAppsFlyerInitParams Init;
Init.DevKey = TEXT("<your dev key>");
#if PLATFORM_IOS
Init.SetAppId(TEXT("123456789"));  // Apple app ID, digits only
#endif
FAppsFlyerApi::Init(Init, [](const FAppsFlyerResult& Result) {
	if (Result.bSuccess)
	{
		FAppsFlyerApi::RegisterSessionReadyListener([](const FAppsFlyerCallbackPayload&) { FAppsFlyerApi::Start(); });
	}
});
// Then check IsSessionReady, in case the session was ready before the listener: see BasicIntegration.md.
```

`init` also sends the plugin name and version to the SDK (`setPluginInfo`), once per launch. You do not call it.

On iOS, to show the App Tracking Transparency prompt before the first request, call `start` after the user answers. [iOS](iOS.md#app-tracking-transparency) shows how.

`start(awaitResponse)`: with `awaitResponse` set to true, the completion waits for the server to answer the launch request.

## Listeners

| Method | Callbacks | Payload | Unregister |
| --- | --- | --- | --- |
| `registerConversionListener` | `OnConversionDataSuccess`, `OnConversionDataFail` | Conversion data; on failure, an object with `error` | `unregisterConversionListener` |
| `registerDeepLinkListener` | `OnDeepLinking` | Unified Deep Linking result; parse it with `UAppsFlyerRpcHelpers::ParseDeepLinkResult` | `unregisterDeepLinkListener` |
| `registerSessionReadyListener` | `OnReady` | Empty. Fires after `init` and on each return to the foreground | `unregisterSessionReadyListener` |

Callbacks run on the game thread. `FAppsFlyerCallbackPayload` holds the payload three ways: `DataJson` (all of it), `Data` (top-level members as strings, other values as JSON text) and, in C++, `Object` (`TSharedPtr<FJsonObject>`).

Register the conversion and deep-link listeners before `init`, so no callback is missed. Register the session-ready listener after `init` has completed: on iOS the SDK stops the app if it is registered before `init` has set the dev key and the Apple app ID. Registering again replaces the earlier callbacks. If the registration fails, the earlier ones are restored. An `unregister…` call removes the callbacks as soon as it is made, before the native SDK answers. Events already on their way to the game thread are dropped too. On iOS, `unregisterConversionListener` and `unregisterDeepLinkListener` only remove the plugin's callbacks, since the iOS SDK has no unsubscribe.

## In-app events

```cpp
FAppsFlyerLogEventParams Event;
Event.EventName = TEXT("af_purchase");
Event.SetEventValues({{TEXT("af_content_id"), TEXT("sku-1")}, {TEXT("af_currency"), TEXT("USD")}});
FAppsFlyerApi::LogEvent(Event);
```

To send numbers as numbers, or nested values, set `EventValuesJson` instead:

```cpp
TSharedPtr<FJsonObject> Values = MakeShared<FJsonObject>();
Values->SetNumberField(TEXT("af_revenue"), 9.99);
Values->SetStringField(TEXT("af_currency"), TEXT("USD"));
Event.EventValuesJson = Values;
```

`bAwaitResponse` (default false) makes the completion wait for the server's answer to the event. By default the call completes as soon as the SDK has queued it.

See [rich in-app events](https://support.appsflyer.com/hc/en-us/articles/115005544169) for event names and values.

## Ad revenue

```cpp
FAppsFlyerLogAdRevenueParams AdRevenue;
AdRevenue.MonetizationNetwork = TEXT("applovin");
AdRevenue.MediationNetwork = EAppsFlyerMediationNetwork::ApplovinMax;
AdRevenue.CurrencyIso4217Code = TEXT("USD");
AdRevenue.Revenue = 0.0123;
AdRevenue.SetAdditionalParameters({{TEXT("ad_unit"), TEXT("rewarded_1")}});
FAppsFlyerApi::LogAdRevenue(AdRevenue);
```

`EAppsFlyerMediationNetwork`: `IronSource`, `ApplovinMax`, `GoogleAdMob`, `Fyber`, `Appodeal`, `Admost`, `Topon`, `Tradplus`, `Yandex`, `Chartboost`, `Unity`, `ToponPte`, `CustomMediation`, `DirectMonetizationNetwork`, `GoogleAdManager`, `CloudX`.

## Deep linking

- **Unified Deep Linking**: register a listener with `registerDeepLinkListener` and parse the payload with `UAppsFlyerRpcHelpers::ParseDeepLinkResult`. When `Status` is `Found`, read `deep_link_value` and the other members from `DeepLink`.
- **A link from game code** (for example a link the player tapped in a web view): `performDeepLinking` with `FAppsFlyerPerformDeepLinkingParams`.
- **Deferred deep links**: `disableAutomaticDeferredDeepLink` before `init` stops the automatic lookup, then `performDeferredDeepLinking` runs it. See [Deep linking](deeplink.md#deferred-deep-links-when-you-choose).
- **Configuration**: `setDeepLinkTimeout`, `setOneLinkCustomDomain`, `setResolveDeepLinkURLs`, `appendParametersToDeepLinkingURL`, `addPushNotificationDeepLinkPath`, `enableFacebookDeferredApplinks`, `setFacebookDeferredAppLink` (iOS).
- **Invites**: `setAppInviteOneLink`, then `generateInviteLink`; `logInvite` records the invite.

Links that open the app (App Links, Universal Links, URI schemes) reach the SDK without code. [Deep linking](deeplink.md) covers the OneLink template, intent filters and the Associated Domains entitlement.

## In-app purchase validation

```cpp
FAppsFlyerValidateAndLogInAppPurchaseParams Purchase;
Purchase.Purchase.PurchaseType = EAppsFlyerPurchaseType::Subscription;  // or OneTimePurchase
Purchase.Purchase.ProductId = TEXT("com.game.monthly");
#if PLATFORM_ANDROID
Purchase.Purchase.PurchaseToken = PlayBillingPurchaseToken;
#else
Purchase.Purchase.TransactionId = StoreKitTransactionId;
#endif
FAppsFlyerApi::ValidateAndLogInAppPurchase(Purchase, [](const FAppsFlyerResult& Result) {
	// Result.DataJson holds the validation response.
});
```

Android uses `PurchaseToken`, iOS uses `TransactionId`; the other one is ignored. On iOS, call `setUseReceiptValidationSandbox(true)` for sandbox purchases. See [ROI360 in-app purchase validation](https://support.appsflyer.com/hc/en-us/articles/207032106).

## Customer user ID and additional data

```cpp
FAppsFlyerApi::SetCustomerUserId(TEXT("user-42"));

FAppsFlyerSetAdditionalDataParams Additional;
Additional.CustomData = {{TEXT("level"), TEXT("12")}};
FAppsFlyerApi::SetAdditionalData(Additional);
```

To send the customer user ID with the install, call `setCustomerUserId` before `start`.

## Consent and privacy

DMA / GDPR consent, before `start`:

```cpp
FAppsFlyerSetConsentDataParams Consent;
Consent.bIsUserSubjectToGDPR = true;
Consent.SetHasConsentForDataUsage(true);
Consent.SetHasConsentForAdsPersonalization(false);
Consent.SetHasConsentForAdStorage(true);
FAppsFlyerApi::SetConsentData(Consent);
```

With a CMP, call `EnableTCFDataCollection(true)` before `start`: the SDK reads the TCF consent string from the device.

Other privacy calls: `anonymizeUser`, `setDisableAdvertisingIdentifiers`, `setSharingFilterForPartners`, `clearUserPii`, and on iOS `setDisableIDFVCollection` and `setDisableCollectASA`.

## Uninstall measurement

Read [uninstall measurement](https://support.appsflyer.com/hc/en-us/articles/210289286) first.

- **iOS**: enable **Enable Remote Notification Support** under **Project Settings > Platforms > iOS**. Pass the APNs device token to `UpdateServerUninstallToken`, hex-encoded. Use `setUseUninstallSandbox(true)` for development builds.
- **Android**: integrate Firebase Cloud Messaging ([guide](https://support.appsflyer.com/hc/en-us/articles/360017822118)). Pass the FCM token to `UpdateServerUninstallToken`, or declare the SDK's `com.appsflyer.FirebaseMessagingServiceListener` service in your manifest.

## Stop and resume

`Stop(true)` stops all SDK activity and network requests. `Stop(false)` resumes it. `IsStopped()` reads the state.

> Known issue: Android SDK 7.0.4 and 7.1.0 send an event logged while stopped once the SDK is resumed. This needs a fix in the Android SDK.

## Android-only methods

`collectDataFromLauncherActivity`, `disableAppSetId`, `getAttributionId`, `getOutOfStore`, `setOutOfStore`, `isPreInstalledApp`, `logSession`, `sendPushNotificationData`, `setAppId`, `setCollectAndroidID`, `setDisableNetworkData`, `setIsUpdate`, `setLogLevel`, `setImeiData`, `setOaidData`, `setAndroidIdData`, `setPreinstallAttribution`.

On iOS they complete with `unsupported_platform`. `unregisterConversionListener` and `unregisterDeepLinkListener` are also Android methods, but on iOS they succeed and remove the plugin's callbacks.

## iOS-only methods

`handlePushNotification`, `setCurrentDeviceLanguage`, `setDisableAppleAdsAttribution`, `setDisableCollectASA`, `setDisableIDFVCollection`, `setDisableSKAdNetwork`, `setFacebookDeferredAppLink`, `setShouldCollectDeviceName`, `setUseReceiptValidationSandbox`, `setUseUninstallSandbox`.

On Android they complete with `unsupported_platform`.

## Full method index

A ✓ marks the platforms that have the method. On the other platform the call completes with `unsupported_platform`. The exception is `unregister…` on iOS: there it only clears the plugin's callbacks, and it succeeds.

| Method (Blueprint node) | Summary | C++: `FAppsFlyerApi::` | Android | iOS | Result |
| --- | --- | --- | :-: | :-: | --- |
| `addPushNotificationDeepLinkPath` | Where to find the deep link in a push payload | `AddPushNotificationDeepLinkPath(const TArray<FString>& DeepLinkPath)` | ✓ | ✓ | — |
| `anonymizeUser` | Stop sending data that identifies the user | `AnonymizeUser(bool bShouldAnonymize)` | ✓ | ✓ | — |
| `appendParametersToDeepLinkingURL` | Add parameters to deep-link URLs that contain a string | `AppendParametersToDeepLinkingURL(const FAppsFlyerAppendParametersToDeepLinkingURLParams& Params)` | ✓ | ✓ | — |
| `clearUserPii` | Clear the user data set with the `setUser…` calls | `ClearUserPii()` | ✓ | ✓ | — |
| `collectDataFromLauncherActivity` | Read attribution data from the launcher activity | `CollectDataFromLauncherActivity()` | ✓ |  | — |
| `disableAppSetId` | Stop collecting the App Set ID | `DisableAppSetId()` | ✓ |  | — |
| `disableAutomaticDeferredDeepLink` | Stop the automatic deferred deep-link lookup | `DisableAutomaticDeferredDeepLink()` | ✓ | ✓ | — |
| `enableFacebookDeferredApplinks` | Read Facebook deferred app links | `EnableFacebookDeferredApplinks(bool bIsEnabled)` | ✓ | ✓ | — |
| `enableTCFDataCollection` | Read the TCF consent string from the device | `EnableTCFDataCollection(bool bShouldCollect)` | ✓ | ✓ | — |
| `generateInviteLink` | Create a OneLink invite URL | `GenerateInviteLink(const FAppsFlyerGenerateInviteLinkParams& Params)` | ✓ | ✓ | string |
| `getAppsFlyerUID` | The AppsFlyer ID of this install | `GetAppsFlyerUID()` | ✓ | ✓ | string or null |
| `getAttributionId` | The Facebook attribution ID | `GetAttributionId()` | ✓ |  | string or null |
| `getHostName` | The custom host name | `GetHostName()` | ✓ | ✓ | string |
| `getHostPrefix` | The custom host prefix | `GetHostPrefix()` | ✓ | ✓ | string |
| `getOutOfStore` | The out-of-store source name | `GetOutOfStore()` | ✓ |  | string or null |
| `getSdkVersion` | The native SDK version | `GetSdkVersion()` | ✓ | ✓ | string |
| `handlePushNotification` | Report a push notification open | `HandlePushNotification(const FAppsFlyerHandlePushNotificationParams& Params)` |  | ✓ | — |
| `init` | Initialize the SDK with the dev key (and the Apple app ID) | `Init(const FAppsFlyerInitParams& Params)` | ✓ | ✓ | — |
| `isPreInstalledApp` | Whether the app was preinstalled | `IsPreInstalledApp()` | ✓ |  | bool |
| `isSessionReady` | Whether the SDK is ready for `start` | `IsSessionReady()` | ✓ | ✓ | bool |
| `isStopped` | Whether the SDK is stopped | `IsStopped()` | ✓ | ✓ | bool |
| `logAdRevenue` | Log ad revenue | `LogAdRevenue(const FAppsFlyerLogAdRevenueParams& Params)` | ✓ | ✓ | — |
| `logAndOpenStore` | Cross-promotion: log the click and open the store | `LogAndOpenStore(const FAppsFlyerLogAndOpenStoreParams& Params)` | ✓ | ✓ | — |
| `logCrossPromoteImpression` | Cross-promotion: log an impression | `LogCrossPromoteImpression(const FAppsFlyerLogCrossPromoteImpressionParams& Params)` | ✓ | ✓ | — |
| `logEvent` | Log an in-app event | `LogEvent(const FAppsFlyerLogEventParams& Params)` | ✓ | ✓ | — |
| `logInvite` | Log an invite | `LogInvite(const FAppsFlyerLogInviteParams& Params)` | ✓ | ✓ | — |
| `logLocation` | Log the device location | `LogLocation(const FAppsFlyerLogLocationParams& Params)` | ✓ | ✓ | — |
| `logSession` | Log a session explicitly | `LogSession()` | ✓ |  | — |
| `performDeepLinking` | Resolve a deep link from game code | `PerformDeepLinking(const FAppsFlyerPerformDeepLinkingParams& Params)` | ✓ | ✓ | — |
| `performDeferredDeepLinking` | Look up the deferred deep link | `PerformDeferredDeepLinking()` | ✓ | ✓ | — |
| `registerConversionListener` | Receive conversion data | `RegisterConversionListener(OnConversionDataSuccess, OnConversionDataFail)` | ✓ | ✓ | — |
| `registerDeepLinkListener` | Receive Unified Deep Linking results | `RegisterDeepLinkListener(OnDeepLinking)` | ✓ | ✓ | — |
| `registerSessionReadyListener` | Know when to call `start` | `RegisterSessionReadyListener(OnReady)` | ✓ | ✓ | — |
| `sendPushNotificationData` | Report push notification data for attribution | `SendPushNotificationData(const FAppsFlyerSendPushNotificationDataParams& Params)` | ✓ |  | — |
| `setAdditionalData` | Custom data sent with every request | `SetAdditionalData(const FAppsFlyerSetAdditionalDataParams& Params)` | ✓ | ✓ | — |
| `setAppId` | Set the app ID after `init` | `SetAppId(const FString& AppId)` | ✓ |  | — |
| `setAppInviteOneLink` | The OneLink template of invite links | `SetAppInviteOneLink(const FString& OneLinkId)` | ✓ | ✓ | — |
| `setCollectAndroidID` | Collect the Android ID | `SetCollectAndroidID(bool bIsCollect)` | ✓ |  | — |
| `setConsentData` | DMA / GDPR consent | `SetConsentData(const FAppsFlyerSetConsentDataParams& Params)` | ✓ | ✓ | — |
| `setCurrencyCode` | Default currency of revenue events | `SetCurrencyCode(const FString& CurrencyCode)` | ✓ | ✓ | — |
| `setCurrentDeviceLanguage` | Report the device language | `SetCurrentDeviceLanguage(const FString& Language)` |  | ✓ | — |
| `setCustomerUserId` | Your own user ID | `SetCustomerUserId(const FString& CustomerId)` | ✓ | ✓ | — |
| `enableDebug` | Detailed SDK logs | `EnableDebug(bool bEnabled)` | ✓ | ✓ | — |
| `setDeepLinkTimeout` | How long to wait for a deep link | `SetDeepLinkTimeout(int64 Timeout)` | ✓ | ✓ | — |
| `setDisableAdvertisingIdentifiers` | Stop collecting advertising IDs | `SetDisableAdvertisingIdentifiers(bool bDisable)` | ✓ | ✓ | — |
| `setDisableAppleAdsAttribution` | Stop Apple Ads attribution | `SetDisableAppleAdsAttribution(bool bDisable)` |  | ✓ | — |
| `setDisableCollectASA` | Stop collecting Apple Search Ads data | `SetDisableCollectASA(bool bDisable)` |  | ✓ | — |
| `setDisableIDFVCollection` | Stop collecting the IDFV | `SetDisableIDFVCollection(bool bDisable)` |  | ✓ | — |
| `setDisableNetworkData` | Stop collecting network operator data | `SetDisableNetworkData(bool bIsDisable)` | ✓ |  | — |
| `setDisableSKAdNetwork` | Stop SKAdNetwork calls | `SetDisableSKAdNetwork(bool bDisable)` |  | ✓ | — |
| `setFacebookDeferredAppLink` | Pass a Facebook deferred app link | `SetFacebookDeferredAppLink(const FAppsFlyerSetFacebookDeferredAppLinkParams& Params)` |  | ✓ | — |
| `setHost` | Custom host | `SetHost(const FAppsFlyerSetHostParams& Params)` | ✓ | ✓ | — |
| `setInstallId` | Custom install ID | `SetInstallId(const FString& InstallId)` | ✓ | ✓ | — |
| `setIsUpdate` | Mark the install as an update | `SetIsUpdate(bool bIsUpdate)` | ✓ |  | — |
| `setLogLevel` | SDK log level | `SetLogLevel(EAppsFlyerLogLevel InLogLevel)` | ✓ |  | — |
| `setMinTimeBetweenSessions` | Minimum seconds between sessions | `SetMinTimeBetweenSessions(int64 Seconds)` | ✓ | ✓ | — |
| `setOneLinkCustomDomain` | Your OneLink custom domains | `SetOneLinkCustomDomain(const TArray<FString>& Domains)` | ✓ | ✓ | — |
| `setOutOfStore` | The out-of-store source name | `SetOutOfStore(const FString& SourceName)` | ✓ |  | — |
| `setImeiData` | Pass the IMEI, where allowed | `SetImeiData(const FString& Imei)` | ✓ |  | — |
| `setOaidData` | Pass the OAID | `SetOaidData(const FString& Oaid)` | ✓ |  | — |
| `setAndroidIdData` | Pass the Android ID | `SetAndroidIdData(const FString& AndroidId)` | ✓ |  | — |
| `setPartnerData` | Data for a specific partner | `SetPartnerData(const FAppsFlyerSetPartnerDataParams& Params)` | ✓ | ✓ | — |
| `setPreinstallAttribution` | Attribution of a preinstalled app | `SetPreinstallAttribution(const FAppsFlyerSetPreinstallAttributionParams& Params)` | ✓ |  | — |
| `setResolveDeepLinkURLs` | Wrapped URLs to resolve to deep links | `SetResolveDeepLinkURLs(const TArray<FString>& Urls)` | ✓ | ✓ | — |
| `setSharingFilterForPartners` | Partners that must not receive data | `SetSharingFilterForPartners(const FAppsFlyerSetSharingFilterForPartnersParams& Params)` | ✓ | ✓ | — |
| `setShouldCollectDeviceName` | Collect the device name | `SetShouldCollectDeviceName(bool bCollect)` |  | ✓ | — |
| `setUseReceiptValidationSandbox` | Validate purchases against the sandbox | `SetUseReceiptValidationSandbox(bool bSandbox)` |  | ✓ | — |
| `setUserEmail` | User email | `SetUserEmail(const FString& Email)` | ✓ | ✓ | — |
| `setUserFbLoginId` | Facebook login ID | `SetUserFbLoginId(const FString& FbLoginId)` | ✓ | ✓ | — |
| `setUserFirstName` | User first name | `SetUserFirstName(const FString& FirstName)` | ✓ | ✓ | — |
| `setUserLastName` | User last name | `SetUserLastName(const FString& LastName)` | ✓ | ✓ | — |
| `setUserPhone` | User phone number | `SetUserPhone(const FAppsFlyerSetUserPhoneParams& Params)` | ✓ | ✓ | — |
| `setUseUninstallSandbox` | Uninstall measurement in the sandbox | `SetUseUninstallSandbox(bool bSandbox)` |  | ✓ | — |
| `start` | Start measuring: install and session | `Start(bool bAwaitResponse = false)` | ✓ | ✓ | — |
| `stop` | Stop or resume all SDK activity | `Stop(bool bShouldStop)` | ✓ | ✓ | — |
| `unregisterConversionListener` | Remove the conversion listener | `UnregisterConversionListener()` | ✓ |  | — |
| `unregisterSessionReadyListener` | Remove the session-ready listener | `UnregisterSessionReadyListener()` | ✓ | ✓ | — |
| `unregisterDeepLinkListener` | Remove the deep-link listener | `UnregisterDeepLinkListener()` | ✓ |  | — |
| `updateServerUninstallToken` | Push token for uninstall measurement | `UpdateServerUninstallToken(const FString& Token)` | ✓ | ✓ | — |
| `validateAndLogInAppPurchase` | Validate a purchase and log it | `ValidateAndLogInAppPurchase(const FAppsFlyerValidateAndLogInAppPurchaseParams& Params)` | ✓ | ✓ | object |
