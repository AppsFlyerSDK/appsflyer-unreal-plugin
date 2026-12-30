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

Register a deep-link listener before `init` (Blueprint node **registerDeepLinkListener**), and parse its payload with `UAppsFlyerRpcHelpers::ParseDeepLinkResult` (Blueprint node **Parse Deep Link Result**). It returns an `FAppsFlyerDeepLinkResult`:

| Field | |
| --- | --- |
| `Status` | `Found`, `NotFound` or `Error` |
| `Error` | The error, when `Status` is `Error` |
| `DeepLink` | The deep link's top-level members, for example `deep_link_value`, `deep_link_sub1`, `campaign`, `is_deferred` |
| `DeepLinkJson` | The whole deep link object as JSON |

The Android and iOS SDKs send different status spellings and shapes. The plugin turns both into this struct.

In C++:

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

Do not call `performDeepLinking` for a link that opened the app: the SDK already resolves it, and the call delivers `onDeepLinking` a second time for the same link.

On Android, as with the native SDK, a link that opens while the game stays in the foreground does not fire `onDeepLinking` right away. The link stays in the game Activity's intent, and the SDK resolves it the next time the game returns from the background, with that session's Launch. The player can then be routed by a link they opened earlier. Calling `performDeepLinking` for such a link does not help: the SDK still resolves it again on that return.

Related calls: `setDeepLinkTimeout`, `disableAutomaticDeferredDeepLink` with `performDeferredDeepLinking` (see [below](#deferred-deep-links-when-you-choose)), `setOneLinkCustomDomain`, `setResolveDeepLinkURLs`, `addPushNotificationDeepLinkPath`.

### Deferred deep links when you choose

By default the SDK looks up the deferred deep link right after the first launch. To run the lookup later, for example after onboarding or consent:

1. Turn off the automatic lookup: call `disableAutomaticDeferredDeepLink` before `init`, on every launch. A call after `init` has no effect.
2. When the game is ready, call `performDeferredDeepLinking` (Blueprint node **performDeferredDeepLinking**). The result arrives in your deep-link listener.

```cpp
FAppsFlyerApi::PerformDeferredDeepLinking();
```

The SDK sends the request once per install. A second call is ignored.

## Android: App Links and URI schemes

The SDK reads the link from the game Activity's intent when the game starts or returns from the background. The plugin keeps the newest intent on the Activity, so your app only needs the intent filters. Add them under **Project Settings > Platforms > Android > Advanced APK Packaging > Extra Settings for \<activity\> section**, or as `ExtraActivitySettings` in `Config/DefaultEngine.ini`:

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
