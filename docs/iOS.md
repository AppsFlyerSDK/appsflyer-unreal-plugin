---
title: iOS
category: 5f9705393c689a065c409b23
parentDoc: 651333ca92aa30003d84d423
order: 5
hidden: true
slug: ue-ios
---

# iOS

The plugin needs no Objective-C or Swift code from you. It ships the AppsFlyer iOS SDK, embeds it in your app, and passes URLs that open the app to it. You configure App Tracking Transparency and Universal Links.

C++ and Blueprint API: [API reference](API.md). Startup order and threads: [SDK 7 lifecycle](SDK7-Lifecycle.md).

### Prerequisites

| Requirement | Notes |
| --- | --- |
| **Unreal Engine** | 5.7, with iOS support |
| **Xcode** | A version your engine supports (tested: Xcode 26.4 with UE 5.7) |
| **Minimum iOS** | 15.0 |
| **Apple developer account** | Signing, and the Associated Domains capability for Universal Links |
| **AppsFlyer dev key and Apple app ID** | Dev key from **App settings** in the AppsFlyer dashboard; the App Store ID, digits only |

### At a glance

1. **Install** the plugin ([Installation](Installation.md)).
2. **Set** the dev key and **Apple App ID** under **Project Settings > Plugins > AppsFlyer SDK** ([Integration](BasicIntegration.md)).
3. **ATT**: add the usage description, turn off auto start, call `start` after the prompt ([below](#app-tracking-transparency)).
4. **Optional:** Universal Links through the Associated Domains entitlement ([Deep linking](deeplink.md#ios-universal-links-and-uri-schemes)).
5. **Package** for iOS and check the [success criteria](#success-criteria).

**On this page:** [Checklist](#integration-checklist) · [What the plugin adds](#what-the-plugin-adds) · [App Tracking Transparency](#app-tracking-transparency) · [Universal Links](#universal-links) · [Uninstall measurement](#uninstall-measurement) · [iOS-only methods](#ios-only-methods) · [Troubleshooting](#troubleshooting)

---

## Integration checklist

- [ ] **1. Plugin** in `Plugins/AppsFlyerSDK` and enabled ([Installation](Installation.md)).
- [ ] **2. Dev key and Apple App ID** in the plugin settings ([Integration](BasicIntegration.md#project-settings)).
- [ ] **3. Callbacks**: `AppsFlyerSDKCallbacks` component in your first level, or your own listeners ([API](API.md#listeners)).
- [ ] **4. ATT**: `NSUserTrackingUsageDescription`, auto start off, `start` after the prompt ([ATT](#app-tracking-transparency)).
- [ ] **5. Universal Links**: Team ID and bundle ID in the OneLink template, Associated Domains entitlement ([Deep linking](deeplink.md#ios-universal-links-and-uri-schemes)).
- [ ] **6. Uninstall measurement** (optional): remote notifications and the APNs token ([below](#uninstall-measurement)).
- [ ] **7. Release build**: turn off **Is Debug**.
- [ ] **8. Build and run**: check the [success criteria](#success-criteria).

### Success criteria

| # | Check | How |
| --- | --- | --- |
| 1 | The app builds and launches | `<App>.app/Frameworks` holds `AppsFlyerLib.framework` and `AppsFlyerRPC.framework` |
| 2 | The ATT prompt shows | On the first launch, before the SDK's first request |
| 3 | The SDK starts | With **Is Debug** on, the device console (filter `AppsFlyer`) shows the launch request and its response |
| 4 | Conversion data arrives | `OnConversionDataReceived` fires on the first launch; `af_status` is `Organic` or `Non-organic` |
| 5 | Deep links (optional) | Opening a OneLink fires `OnDeepLinking` with `Status` `Found`, on a cold and a warm start |

---

## What the plugin adds

| What | Details |
| --- | --- |
| `AppsFlyerLib.xcframework` 7.1.0 | The AppsFlyer iOS SDK, dynamic, embedded in `<App>.app/Frameworks` and signed with the app |
| `AppsFlyerRPC.xcframework` 7.1.0 | The AppsFlyer bridge the plugin calls, dynamic, embedded the same way |
| Privacy manifests | Both frameworks carry `PrivacyInfo.xcprivacy`, and both manifests reach the app package |
| System frameworks | `AdSupport`, `AdServices`, `AppTrackingTransparency`, `CoreTelephony`, `Security`, `StoreKit`, `SystemConfiguration`, `CFNetwork` |
| URL handling | URI schemes and Universal Links that open the app are passed to the SDK, on a cold and a warm start |

## App Tracking Transparency

To read the IDFA, the app must ask the user with the ATT prompt. The install request should go out after the answer.

1. Add the usage description under **Project Settings > Platforms > iOS > Additional Plist Data**:

   ```xml
   <key>NSUserTrackingUsageDescription</key><string>Your data will be used to measure ad campaigns and deliver personalized ads.</string>
   ```

2. Turn off **Automatically start the AppsFlyer SDK** in the plugin settings.
3. On session ready, show the prompt, then call `start`. iOS shows the prompt only to an active app, and once per install. Later requests return the saved answer at once.

   ```cpp
   // In a .cpp of your game module. UnrealBuildTool compiles .cpp files as Objective-C++ on iOS.
   #if PLATFORM_IOS
   #import <AppTrackingTransparency/AppTrackingTransparency.h>
   #endif

   FAppsFlyerApi::RegisterSessionReadyListener([](const FAppsFlyerCallbackPayload&) {
   #if PLATFORM_IOS
   	dispatch_async(dispatch_get_main_queue(), ^{
   		[ATTrackingManager requestTrackingAuthorizationWithCompletionHandler:^(ATTrackingManagerAuthorizationStatus) {
   			AsyncTask(ENamedThreads::GameThread, []() { FAppsFlyerApi::Start(); });
   		}];
   	});
   #else
   	FAppsFlyerApi::Start();
   #endif
   });
   ```

   Add `"ApplicationCore"` to your module's private dependencies on iOS. The demo's `Source/Demo/DemoAppsFlyerStart.cpp` is a complete version: it waits for the app to become active, and starts once per foreground cycle.

SDK 6's `waitForATTUserAuthorizationWithTimeoutInterval` is gone in SDK 7. Delaying `start` replaces it.

## Universal Links

See [Deep linking](deeplink.md#ios-universal-links-and-uri-schemes): the Associated Domains entitlement through **Premade Entitlements**.

## Uninstall measurement

Enable **Enable Remote Notification Support** under **Project Settings > Platforms > iOS**, then pass the APNs device token, hex-encoded, to `UpdateServerUninstallToken`. Use `setUseUninstallSandbox(true)` in development builds ([API](API.md#uninstall-measurement)).

## iOS-only methods

See [API: iOS-only methods](API.md#ios-only-methods). On Android they complete with `unsupported_platform`.

## Troubleshooting

| Symptom | What to do |
| --- | --- |
| No AppsFlyer lines in the device console | Turn on **Is Debug**, check the dev key and the **Apple App ID**, and filter by `AppsFlyer` in Console.app |
| The ATT prompt does not show | The request was made while the app was not active, or the prompt was already answered for this install. Reinstall the app to see it again |
| The install request goes out before the ATT answer | **Automatically start the AppsFlyer SDK** is still on |
| Privacy manifest missing from the archive | Check that `<App>.app/Frameworks` holds both frameworks, each with `PrivacyInfo.xcprivacy` |
| A Universal Link opens Safari instead of the app | The entitlement is missing from the build, the provisioning profile lacks Associated Domains, or the Team ID / bundle ID in the OneLink template is wrong |
| A call completes with `unsupported_platform` | The method is Android-only ([API](API.md#android-only-methods)) |
