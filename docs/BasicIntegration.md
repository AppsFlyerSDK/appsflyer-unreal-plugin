---
title: Integration
category: 5f9705393c689a065c409b23
parentDoc: 651333ca92aa30003d84d423
order: 2
hidden: true
slug: ue-integration
---

# Integration

The plugin does not start the AppsFlyer SDK. Your game owns the setup: it registers the listeners, passes the dev key to `init` and calls `start`. Run the setup once per launch, on Android and iOS.

## Where to run it

Run it after the engine has started, for example in your `UGameInstance::Init` override or in the **Event Init** of your Game Instance Blueprint. Not from a game module's `StartupModule`: in a monolithic build it can run before the plugin is ready, and the calls fail with `not_started`.

## Setup order

The calls reach the SDK in the order you make them, so make them in this order:

1. **Listeners**: conversion data and deep links, so no early event is missed.
2. **Settings the SDK reads at init or sends with the first request**: for example `enableDebug`, `setCustomerUserId`, `setConsentData` or `enableTCFDataCollection`, `setCurrencyCode`, `disableAppSetId` (Android), `setDisableSKAdNetwork` (iOS), `disableAutomaticDeferredDeepLink`.
3. **`init`** with the dev key, and the Apple app ID on iOS.
4. **Session-ready listener**, which calls `start`. Register it from the `init` completion: on iOS the SDK stops the app if this listener is registered before `init` has set the dev key and the Apple app ID. Then check `isSessionReady`, in case the session became ready before the listener was in place.

```cpp
#include "AppsFlyerRpcHelpers.h"
#include "Generated/AppsFlyerApi.h"
#include "Misc/CoreDelegates.h"

namespace
{
	// The session-ready listener and the IsSessionReady check below can both fire for the same
	// session: start once per foreground cycle.
	bool bStartRequested = false;

	void StartOnce()
	{
		if (!bStartRequested)
		{
			bStartRequested = true;
			FAppsFlyerApi::Start();
		}
	}
}

void UMyGameInstance::Init()
{
	Super::Init();

	// Allow the next start when the app goes to the background.
	FCoreDelegates::ApplicationWillEnterBackgroundDelegate.AddLambda([]() { bStartRequested = false; });

	// 1. Listeners.
	FAppsFlyerApi::RegisterConversionListener(
		[](const FAppsFlyerCallbackPayload& Data) {
			const FString Status = Data.Data.FindRef(TEXT("af_status"));  // "Organic" or "Non-organic"
		},
		[](const FAppsFlyerCallbackPayload& Error) { /* Error.Data["error"] */ });
	FAppsFlyerApi::RegisterDeepLinkListener([](const FAppsFlyerCallbackPayload& Payload) {
		const FAppsFlyerDeepLinkResult DeepLink = UAppsFlyerRpcHelpers::ParseDeepLinkResult(Payload);
		if (DeepLink.Status == EAppsFlyerDeepLinkStatus::Found)
		{
			const FString Value = DeepLink.DeepLink.FindRef(TEXT("deep_link_value"));
		}
	});

	// 2. Settings.
#if !UE_BUILD_SHIPPING
	FAppsFlyerApi::EnableDebug(true);
#endif

	// 3. init.
	FAppsFlyerInitParams Params;
	Params.DevKey = TEXT("<your dev key>");
#if PLATFORM_IOS
	Params.SetAppId(TEXT("123456789"));  // Apple app ID, digits only
#endif
	FAppsFlyerApi::Init(Params, [](const FAppsFlyerResult& Result) {
		if (!Result.bSuccess)
		{
			return;
		}
		// 4. start on each session-ready: after init, and on each return to the foreground.
		FAppsFlyerApi::RegisterSessionReadyListener(
			[](const FAppsFlyerCallbackPayload&) { StartOnce(); },
			[](const FAppsFlyerResult&) {
				// The session may have become ready before the listener was in place.
				FAppsFlyerApi::IsSessionReady([](const FAppsFlyerBoolResult& Ready) {
					if (Ready.bSuccess && Ready.Value)
					{
						StartOnce();
					}
				});
			});
	});
}
```

In Blueprint, use the same nodes from **AppsFlyer | SDK 7**: **registerConversionListener**, **registerDeepLinkListener** (read the payload with **Parse Deep Link Result**), then **init (async)**, and from its **On Success** pin **registerSessionReadyListener** with **start** in its event.

Listener callbacks run on the game thread. They may fire before the first level has loaded, so keep what you need in the Game Instance or a subsystem rather than in a level actor.

## Before the first request

`start` sends the install or session. Call it later, from the session-ready listener, when something must happen first:

- On iOS, the App Tracking Transparency prompt, so the install request carries the user's answer ([iOS guide](iOS.md#app-tracking-transparency)).
- Collecting consent and passing it with `setConsentData`.
- Setting the customer user ID with `setCustomerUserId`, so it is sent with the install.

See [SDK 7 lifecycle](SDK7-Lifecycle.md) for the full startup sequence.

## Keep the dev key out of source control

The plugin has no settings page. Keep the dev key wherever your project keeps other keys, for example in a config section that you read with `GConfig`:

```ini
; Config/Android/AndroidEngine.ini and Config/IOS/IOSEngine.ini, not committed
[MyGame.AppsFlyer]
DevKey=<your dev key>
```

```cpp
FString DevKey;
GConfig->GetString(TEXT("MyGame.AppsFlyer"), TEXT("DevKey"), DevKey, GEngineIni);
```

The Demo does this in `UE_5.1_Demo/Demo/Source/Demo/DemoAppsFlyerStart.cpp`.

## Receive conversion data and deep links

| Listener | Payload |
| --- | --- |
| `registerConversionListener`, success | `Data` holds the top-level members of the conversion data as strings, for example `af_status` and `media_source`. `DataJson` holds all of it. |
| `registerConversionListener`, failure | `Data["error"]`: the error message. |
| `registerDeepLinkListener` | Parse with `UAppsFlyerRpcHelpers::ParseDeepLinkResult` (Blueprint: **Parse Deep Link Result**): `Status` (`Found`, `NotFound`, `Error`), `Error`, and `DeepLink` (the deep link's top-level members, for example `deep_link_value`). |

See [Listeners](API.md#listeners) and [Deep linking](deeplink.md) for OneLink setup.

## Calling the SDK

Use the **AppsFlyer | SDK 7** Blueprint nodes or `FAppsFlyerApi` in C++, for example to log in-app events:

```cpp
FAppsFlyerLogEventParams Event;
Event.EventName = TEXT("af_level_achieved");
Event.SetEventValues({{TEXT("af_level"), TEXT("5")}});
FAppsFlyerApi::LogEvent(Event);
```

See the [API reference](API.md).
