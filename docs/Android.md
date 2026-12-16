---
title: Android
category: 5f9705393c689a065c409b23
parentDoc: 651333ca92aa30003d84d423
order: 4
hidden: true
slug: ue-android
---

# Android

The plugin needs no Java or Kotlin code from you. It adds the AppsFlyer Android SDK to the Gradle build of your app and passes the app's launch and deep-link intents to it.

C++ and Blueprint API: [API reference](API.md). Startup order and threads: [SDK 7 lifecycle](SDK7-Lifecycle.md).

### Prerequisites

| Requirement | Notes |
| --- | --- |
| **Unreal Engine** | 5.7, with Android support installed (Android Studio, SDK, NDK and JDK as your engine version requires) |
| **Minimum API level** | Your engine's minimum (UE 5.7: API 26). The AppsFlyer SDK itself supports API 21 and later |
| **Network access at build time** | Gradle downloads the AppsFlyer SDK from Maven Central and `https://art.af-sdk.io/android/maven/` |
| **AppsFlyer dev key** | From **App settings** in the AppsFlyer dashboard |

### At a glance

1. **Install** the plugin ([Installation](Installation.md)).
2. **Set** the dev key under **Project Settings > Plugins > AppsFlyer SDK** ([Integration](BasicIntegration.md)).
3. **Add** the `AppsFlyerSDKCallbacks` component to an actor to receive conversion data and deep links.
4. **Optional:** intent filters for OneLink App Links and URI schemes ([Deep linking](deeplink.md#android-app-links-and-uri-schemes)).
5. **Package** for Android and check the [success criteria](#success-criteria).

**On this page:** [Checklist](#integration-checklist) · [What the plugin adds](#what-the-plugin-adds) · [Privacy and the advertising ID](#privacy-and-the-advertising-id) · [Uninstall measurement](#uninstall-measurement) · [Android-only methods](#android-only-methods) · [Troubleshooting](#troubleshooting)

---

## Integration checklist

- [ ] **1. Plugin** in `Plugins/AppsFlyerSDK` and enabled ([Installation](Installation.md)).
- [ ] **2. Dev key** in the plugin settings. Keep it out of source control if you need to ([Integration](BasicIntegration.md#project-settings)).
- [ ] **3. Callbacks**: `AppsFlyerSDKCallbacks` component in your first level, or your own listeners ([API](API.md#listeners)).
- [ ] **4. Deep links**: intent filters and the SHA-256 fingerprint in the OneLink template, if you use OneLink ([Deep linking](deeplink.md#android-app-links-and-uri-schemes)).
- [ ] **5. Custom Gradle setup**: if `settings.gradle` uses `FAIL_ON_PROJECT_REPOS`, add the AppsFlyer repository there ([below](#custom-gradle-setups)).
- [ ] **6. Advertising ID**: remove the `AD_ID` permission if your app must not use it ([Privacy](#privacy-and-the-advertising-id)).
- [ ] **7. Release build**: turn off **Is Debug**.
- [ ] **8. Build and run**: check the [success criteria](#success-criteria).

### Success criteria

| # | Check | How |
| --- | --- | --- |
| 1 | The APK builds | Gradle resolves `com.appsflyer:af-android-sdk` 7.1.0 |
| 2 | The SDK starts | With **Is Debug** on, logcat (filter `AppsFlyer`) shows the SDK's launch request and its response |
| 3 | Conversion data arrives | `OnConversionDataReceived` fires on the first launch; `af_status` is `Organic` or `Non-organic` |
| 4 | Sessions | Each return to the foreground starts a new session (session-ready fires again) |
| 5 | Deep links (optional) | Opening a OneLink fires `OnDeepLinking` with `Status` `Found`, on a cold and a warm start |

---

## What the plugin adds

The plugin changes the Android build that Unreal generates. You don't edit these files.

| Where | What |
| --- | --- |
| Gradle repositories | `mavenCentral()` and `https://art.af-sdk.io/android/maven/`. Android SDK 7.1.0 and later are published only to the latter |
| Gradle dependencies | `com.appsflyer:af-android-sdk-bom:7.1.0`, `af-android-sdk`, `af-android-plugin-bridge:7.1.0`, `com.android.installreferrer:installreferrer:2.2`, and the plugin's own bridge library |
| Manifest | `INTERNET` and `ACCESS_NETWORK_STATE`. The SDK's own manifest adds `com.google.android.gms.permission.AD_ID` |
| Activity | Launch and deep-link intents, including those of a running app, are passed to the SDK |
| R8 / ProGuard | Keep rules for the plugin's bridge, so minified builds work |

### Custom Gradle setups

The AppsFlyer repository is declared in the project's `build.gradle`. If your build uses `dependencyResolutionManagement` with `RepositoriesMode.FAIL_ON_PROJECT_REPOS` in `settings.gradle`, Gradle rejects that. Add `https://art.af-sdk.io/android/maven/` to the repositories in `settings.gradle` instead.

## Privacy and the advertising ID

- **Google Play `AD_ID`**: if your app must not use the advertising ID (for example apps for children), remove the permission in your manifest with `tools:node="remove"`, or call `setDisableAdvertisingIdentifiers(true)`.
- **App Set ID**: turn on **Disable AppSetId collection** in the plugin settings, or call `disableAppSetId`.
- **Consent**: DMA / GDPR and TCF ([API](API.md#consent-and-privacy)).

## Uninstall measurement

Integrate Firebase Cloud Messaging, then pass the FCM token to `UpdateServerUninstallToken` ([API](API.md#uninstall-measurement)).

## Android-only methods

See [API: Android-only methods](API.md#android-only-methods). On iOS they complete with `unsupported_platform`.

## Troubleshooting

| Symptom | What to do |
| --- | --- |
| `Could not find com.appsflyer:af-android-sdk:7.1.0` | The `art.af-sdk.io` repository is missing. See [Custom Gradle setups](#custom-gradle-setups) |
| No AppsFlyer lines in logcat | Turn on **Is Debug**, check that the dev key is set for Android, and filter logcat by `AppsFlyer`. Plugin messages from the engine log start with `LogAppsFlyerSDK` |
| No conversion data | Check that an `AppsFlyerSDKCallbacks` component is in the level, and that your code does not register its own conversion listener (it replaces the component's events) |
| A call completes with `unsupported_platform` | The method is iOS-only ([API](API.md#ios-only-methods)) |
| No deep link on a warm start | Check that the intent filter is on the game activity and that App Links verification passed (`adb shell pm get-app-links <package>`) |
| An event logged during `stop(true)` is sent after `stop(false)` | Known Android SDK issue (DELIVERY-139540), not fixed yet |
