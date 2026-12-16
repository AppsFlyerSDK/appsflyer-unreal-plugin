---
title: Deep Linking
category: 5f9705393c689a065c409b23
parentDoc: 651333ca92aa30003d84d423
order: 3
hidden: true
slug: ue-deep-linking
---

# Deep linking

SDK 7 uses Unified Deep Linking (UDL): one callback, `onDeepLinking`, for both cases.

- **Direct deep linking**: the app is installed, and the user opens it from a OneLink.
- **Deferred deep linking**: the user installs the app from a OneLink. The deep link comes on the first launch.

Read the [OneLink deep linking guide](https://support.appsflyer.com/hc/en-us/articles/208874366) and [Unified Deep Linking](https://dev.appsflyer.com/hc/docs/unified-deep-linking-udl) first.

## Receive the deep link

**Blueprint or Settings start**: add the `AppsFlyerSDKCallbacks` component to an actor and bind **On Deep Linking** (see [Integration](BasicIntegration.md#receive-conversion-data-and-deep-links)). It receives an `FAppsFlyerDeepLinkResult`:

| Field | |
| --- | --- |
| `Status` | `Found`, `NotFound` or `Error` |
| `Error` | The error, when `Status` is `Error` |
| `DeepLink` | The deep link's top-level members, for example `deep_link_value`, `deep_link_sub1`, `campaign`, `is_deferred` |
| `DeepLinkJson` | The whole deep link object as JSON |

The Android and iOS SDKs send different status spellings and shapes. The plugin turns both into this struct.

**C++**: register the listener yourself, before `init`, and parse the payload:

```cpp
#include "AppsFlyerRpcHelpers.h"
#include "Generated/AppsFlyerApi.h"

FAppsFlyerApi::RegisterDeepLinkListener([](const FAppsFlyerCallbackPayload& Payload) {
	const FAppsFlyerDeepLinkResult Result = UAppsFlyerRpcHelpers::ParseDeepLinkResult(Payload);
	if (Result.Status == EAppsFlyerDeepLinkStatus::Found)
	{
		const FString Value = Result.DeepLink.FindRef(TEXT("deep_link_value"));
		// Route the player.
	}
});
```

The callback runs on the game thread, on a cold start (the app was launched by the link) and on a warm start (the app was in the background).

Related calls: `setDeepLinkTimeout`, `disableAutomaticDeferredDeepLink` with `performDeferredDeepLinking` (see [below](#deferred-deep-links-when-you-choose)), `setOneLinkCustomDomain`, `setResolveDeepLinkURLs`, `addPushNotificationDeepLinkPath`.

### Deferred deep links when you choose

By default the SDK looks up the deferred deep link right after the first launch. To run the lookup later, for example after onboarding or consent:

1. Turn off the automatic lookup before `init`, on every launch:
   - **Settings start**: turn on **Disable automatic deferred deep link** in **Project Settings > Plugins > AppsFlyer SDK**. The plugin calls `disableAutomaticDeferredDeepLink` before `init`.
   - **Code start** (no dev key in the settings): call `disableAutomaticDeferredDeepLink` before `init`. A call after `init` has no effect.
2. When the game is ready, call `performDeferredDeepLinking` (Blueprint node **performDeferredDeepLinking**). The result arrives in `OnDeepLinking`.

```cpp
FAppsFlyerApi::PerformDeferredDeepLinking();
```

The SDK sends the request once per install. A second call is ignored.

## Android: App Links and URI schemes

The plugin passes the launch intent and each new intent to the SDK. Your app only needs the intent filters. Add them under **Project Settings > Platforms > Android > Advanced APK Packaging > Extra Settings for \<activity\> section**, or as `ExtraActivitySettings` in `Config/DefaultEngine.ini`:

```xml
<intent-filter android:autoVerify="true">
    <action android:name="android.intent.action.VIEW" />
    <category android:name="android.intent.category.DEFAULT" />
    <category android:name="android.intent.category.BROWSABLE" />
    <data android:scheme="https" android:host="yourapp.onelink.me" android:pathPrefix="/AbCd" />
</intent-filter>
<intent-filter>
    <action android:name="android.intent.action.VIEW" />
    <category android:name="android.intent.category.DEFAULT" />
    <category android:name="android.intent.category.BROWSABLE" />
    <data android:scheme="yourscheme" />
</intent-filter>
```

For App Links, add the app's SHA-256 signing certificate fingerprint to the OneLink template in the dashboard ([guide](https://support.appsflyer.com/hc/en-us/articles/115005314223)).

## iOS: Universal Links and URI schemes

The plugin passes URI schemes and Universal Links that open the app to the SDK, on a cold and a warm start. You add only the configuration below.

1. In the OneLink template, set the Team ID and bundle ID. AppsFlyer hosts the `apple-app-site-association` file.
2. Add the Associated Domains entitlement. Create an entitlements file and point **Project Settings > Platforms > iOS > Premade Entitlements** (`PremadeIOSEntitlements`) at it:

   ```xml
   <?xml version="1.0" encoding="UTF-8"?>
   <!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
   <plist version="1.0">
   <dict>
       <key>com.apple.developer.associated-domains</key>
       <array>
           <string>applinks:yourapp.onelink.me</string>
       </array>
   </dict>
   </plist>
   ```

   The App ID in your provisioning profile needs the Associated Domains capability.
3. For a URI scheme, add it under **Project Settings > Platforms > iOS > Additional Plist Data** as `CFBundleURLTypes`.

The demo project (`UE_5.1_Demo/Demo`) has a working setup on both platforms: `Config/DefaultEngine.ini` and `Build/IOS/Resources/Demo.entitlements`.
