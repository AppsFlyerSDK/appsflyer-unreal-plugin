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
2. **Set up** the SDK in your game: conversion and deep-link listeners, then `init` with the dev key and `start` ([Integration](BasicIntegration.md)).
3. **Optional:** intent filters for OneLink App Links and URI schemes ([Deep linking](deeplink.md#android-app-links-and-uri-schemes)).
4. **Package** for Android and check the [success criteria](#success-criteria).

**On this page:** [Checklist](#integration-checklist) · [What the plugin adds](#what-the-plugin-adds) · [Privacy and the advertising ID](#privacy-and-the-advertising-id) · [Uninstall measurement](#uninstall-measurement) · [Android-only methods](#android-only-methods) · [Troubleshooting](#troubleshooting)

---

## Integration checklist

- [ ] **1. Plugin** in `Plugins/AppsFlyerSDK` and enabled ([Installation](Installation.md)).
- [ ] **2. Setup** in your game: dev key passed to `init`, kept out of source control if you need to ([Integration](BasicIntegration.md#keep-the-dev-key-out-of-source-control)).
- [ ] **3. Listeners**: conversion and deep-link listeners registered before `init` ([API](API.md#listeners)).
- [ ] **4. Deep links**: intent filters and the SHA-256 fingerprint in the OneLink template, if you use OneLink ([Deep linking](deeplink.md#android-app-links-and-uri-schemes)).
- [ ] **5. Custom Gradle setup**: if `settings.gradle` uses `FAIL_ON_PROJECT_REPOS`, add the AppsFlyer repository there ([below](#custom-gradle-setups)).
- [ ] **6. Advertising ID**: remove the `AD_ID` permission if your app must not use it ([Privacy](#privacy-and-the-advertising-id)).
- [ ] **7. Release build**: no `enableDebug(true)`.
- [ ] **8. Build and run**: check the [success criteria](#success-criteria).

### Success criteria

| # | Check | How |
| --- | --- | --- |
| 1 | The APK builds | Gradle resolves `com.appsflyer:af-android-sdk` 7.1.0 |
| 2 | The SDK starts | With `enableDebug(true)` before `init`, logcat (filter `AppsFlyer`) shows the SDK's launch request and its response |
| 3 | Conversion data arrives | Your conversion listener's success callback fires on the first launch; `af_status` is `Organic` or `Non-organic` |
| 4 | Sessions | Each return to the foreground starts a new session (session-ready fires again) |
| 5 | Deep links (optional) | Opening a OneLink fires your deep-link listener; `ParseDeepLinkResult` gives `Status` `Found`, on a cold and a warm start |

---

## What the plugin adds

The plugin changes the Android build that Unreal generates. You don't edit these files.

| Where | What |
| --- | --- |
| Gradle repositories | `mavenCentral()` and `https://art.af-sdk.io/android/maven/`. Android SDK 7.1.0 and later are published only to the latter |
| Gradle dependencies | `com.appsflyer:af-android-sdk-bom:7.1.0`, `af-android-sdk`, `af-android-plugin-bridge:7.1.0`, `com.android.installreferrer:installreferrer:2.2`, and the plugin's own bridge library |
| Manifest | `INTERNET` and `ACCESS_NETWORK_STATE`. The SDK's own manifest adds `com.google.android.gms.permission.AD_ID` |
| Activity | A deep-link intent that reaches the running game is set on the Activity, so the SDK reads it on the next return to the foreground |
| R8 / ProGuard | Keep rules for the plugin's bridge, so minified builds work |

### Custom Gradle setups

The AppsFlyer repository is declared in the project's `build.gradle`. If your build uses `dependencyResolutionManagement` with `RepositoriesMode.FAIL_ON_PROJECT_REPOS` in `settings.gradle`, Gradle rejects that. Add `https://art.af-sdk.io/android/maven/` to the repositories in `settings.gradle` instead.

## Privacy and the advertising ID

- **Google Play `AD_ID`**: if your app must not use the advertising ID (for example apps for children), remove the permission in your manifest with `tools:node="remove"`, or call `setDisableAdvertisingIdentifiers(true)`.
- **App Set ID**: call `disableAppSetId` before `init`.
- **Consent**: DMA / GDPR and TCF ([API](API.md#consent-and-privacy)).

## Uninstall measurement

Integrate Firebase Cloud Messaging, then pass the FCM token to `UpdateServerUninstallToken` ([API](API.md#uninstall-measurement)).

## Android-only methods

See [API: Android-only methods](API.md#android-only-methods). On iOS they complete with `unsupported_platform`.

## Troubleshooting

| Symptom | What to do |
| --- | --- |
| `Could not find com.appsflyer:af-android-sdk:7.1.0` | The `art.af-sdk.io` repository is missing. See [Custom Gradle setups](#custom-gradle-setups) |
| No AppsFlyer lines in logcat | Check that your game calls `init` and `start`, call `enableDebug(true)` before `init`, check the dev key, and filter logcat by `AppsFlyer`. Plugin messages from the engine log start with `LogAppsFlyerSDK` |
| No conversion data | Register the conversion listener before `init`, and register it once: registering again replaces the earlier callbacks |
| A call completes with `unsupported_platform` | The method is iOS-only ([API](API.md#ios-only-methods)) |
| No deep link on a warm start | Check that the intent filter is on the game activity and that App Links verification passed (`adb shell pm get-app-links <package>`) |
| An event logged during `stop(true)` is sent after `stop(false)` | Known Android SDK issue, not fixed yet |
