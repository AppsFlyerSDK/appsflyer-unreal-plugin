---
title: Integration
category: 5f9705393c689a065c409b23
parentDoc: 651333ca92aa30003d84d423
order: 2
hidden: true
slug: ue-integration
---

# Integration

With a dev key in the project settings, the plugin starts the AppsFlyer SDK by itself when the game launches on Android and iOS. No code is needed for installs, sessions, conversion data and deep links.

## Project settings

Open **Edit > Project Settings > Plugins > AppsFlyer SDK**.

| Setting | Platform | Description |
| --- | --- | --- |
| AppsFlyer Dev Key | both | From **App settings** in the AppsFlyer dashboard. Leave it empty to start the SDK from your own code (see [API](API.md#start-the-sdk)). |
| AppsFlyer Dev Key IOS | iOS | Optional: used on iOS instead of the key above. |
| Apple App ID | iOS | The App Store ID, digits only, for example `123456789` (the `id` prefix is also accepted). |
| Is Debug | both | Detailed SDK logs. Turn it off for release builds. |
| Currency Code | iOS | Default currency of revenue events, for example `USD`. |
| Disable SKAdNetwork | iOS | Stops the SDK's SKAdNetwork calls. |
| Automatically start the AppsFlyer SDK | both | See [below](#automatic-start). |
| Instruct the SDK to collect the TCF data from the device | both | Turn on with a CMP: the SDK reads the TCF consent string from the device. |
| Disable AppSetId collection | Android | The SDK does not collect the App Set ID. |
| Disable automatic deferred deep link | both | The SDK does not look up the deferred deep link after init. Call `performDeferredDeepLinking` when the game is ready. See [Deep linking](deeplink.md#deferred-deep-links-when-you-choose). |

The settings are stored in `Config/DefaultEngine.ini` under `[/Script/AppsFlyerSDK.AppsFlyerSDKSettings]`. To keep the dev key out of source control, move `appsFlyerDevKey` into `Config/Android/AndroidEngine.ini` and `Config/IOS/IOSEngine.ini` and don't commit those files.

## What the plugin does at launch

When the game launches, the plugin:

1. registers the conversion and deep-link listeners that feed the [`AppsFlyerSDKCallbacks` component](#receive-conversion-data-and-deep-links);
2. applies the settings above (debug logs, currency, TCF, SKAdNetwork, App Set ID, automatic deferred deep link);
3. initializes the SDK with the dev key, and the Apple app ID on iOS;
4. waits for the SDK to be ready (session ready).

With **Automatically start the AppsFlyer SDK** on, it then calls `start`, and again each time the app returns to the foreground. See [SDK 7 lifecycle](SDK7-Lifecycle.md) for the full startup sequence.

## Automatic start

- **On** (default): `start` runs as soon as the SDK is ready, and again each time the app returns to the foreground. The install and each session are reported with no code.
- **Off**: the plugin stops after step 4, and your game calls `start` when it is ready.

Turn it off when something must happen before the first request:

- On iOS, showing the App Tracking Transparency prompt, so the install request carries the user's answer ([iOS guide](iOS.md#app-tracking-transparency)).
- Collecting consent and passing it with `setConsentData`.
- Setting the customer user ID with `setCustomerUserId`, so it is sent with the install.

Call `start` from the session-ready listener, so it also runs when the app returns to the foreground:

```cpp
FAppsFlyerApi::RegisterSessionReadyListener([](const FAppsFlyerCallbackPayload&) {
	// Consent, customer user ID, ATT answer...
	FAppsFlyerApi::Start();
});
```

## Receive conversion data and deep links

Add the `AppsFlyerSDKCallbacks` component (`UAppsFlyerSDKCallbacks`, group **AppsFlyerSDK** in **Add Component**) to any actor in your level, and bind its events:

| Event | Payload |
| --- | --- |
| `OnConversionDataReceived` | `FAppsFlyerConversionData`: `InstallData` holds the top-level members of the conversion data, for example `af_status` and `media_source`. |
| `OnConversionDataRequestFailure` | The error message. |
| `OnDeepLinking` | `FAppsFlyerDeepLinkResult`: `Status` (`Found`, `NotFound`, `Error`), `Error`, and `DeepLink` (the deep link's top-level members, for example `deep_link_value`). |

Events run on the game thread. Conversion data often arrives before the first level has loaded. Such an event is held and delivered on the next tick to the first component that begins play, once, so it is not lost.

These events come from the listeners the plugin registers at launch. A game that registers its own listener with `FAppsFlyerApi` gets that listener's events in C++ instead, and the component no longer receives them.

See [Deep linking](deeplink.md) for OneLink setup.

## Calling the SDK

Use the **AppsFlyer | SDK 7** Blueprint nodes or `FAppsFlyerApi` in C++, for example to log in-app events:

```cpp
FAppsFlyerLogEventParams Event;
Event.EventName = TEXT("af_level_achieved");
Event.SetEventValues({{TEXT("af_level"), TEXT("5")}});
FAppsFlyerApi::LogEvent(Event);
```

See the [API reference](API.md).
