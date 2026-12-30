# Release Notes

### 7.1.0
Release type: **Major**

**Overview and Highlights:**

- **AppsFlyer SDK 7**: Android SDK 7.1.0 (BOM) and iOS `AppsFlyerLib` 7.1.0, called through the AppsFlyer RPC bridge 7.1.0.
- **Full API**: all 80 SDK 7 methods as C++ (`FAppsFlyerApi`) and Blueprint nodes (`UAppsFlyerSDKLibrary`, category **AppsFlyer | SDK 7**), generated from the AppsFlyer RPC schema 1.3.1.
- **Asynchronous calls**: every call runs off the game thread, in the order it was made, and completes once, on the game thread.
- **Async Blueprint nodes**: `init`, `start`, `getAppsFlyerUID` and `validateAndLogInAppPurchase` also come as async nodes with On Success and On Failure pins.
- **Unified Deep Linking**: `registerDeepLinkListener`, parsed with `ParseDeepLinkResult` into `FAppsFlyerDeepLinkResult`, on cold and warm starts, on Android and iOS.
- **App-owned setup**: the game registers its listeners, calls `init` and `start`, as in the other AppsFlyer SDK 7 plugins. See [Integration](docs/BasicIntegration.md).
- **iOS**: dynamic `AppsFlyerLib` and `AppsFlyerRPC` xcframeworks embedded with their privacy manifests. Universal Links and URI schemes reach the SDK on cold and warm starts. Minimum iOS 15.0.
- **Android**: the SDK comes from `https://art.af-sdk.io/android/maven/`, which the plugin adds to the Gradle build.
- **Errors**: a call that gets no native answer within 30 s fails with `ErrorCode` `timeout` (the bridges' `504`).

**Breaking changes:**

- `UAppsFlyerSDKBlueprint` is removed. Use `FAppsFlyerApi` or the SDK 7 Blueprint nodes. See the [migration guide](docs/Migration-Guide.md).
- **The plugin no longer starts the SDK.** The **Project Settings > Plugins > AppsFlyer SDK** page and the `UAppsFlyerSDKCallbacks` component are removed. A project that only set a dev key in 6.x reports nothing after the update until it adds the setup ([migration guide](docs/Migration-Guide.md#the-plugin-no-longer-starts-the-sdk)).
- `waitForATTUserAuthorizationWithTimeoutInterval` and `advertisingIdentifier` have no SDK 7 equivalent.
- Unreal Engine 4 is no longer supported. Developed and tested on UE 5.7.

**Known issues:**

- Android SDK 7.0.4 and 7.1.0 send an event logged while the SDK is stopped once it is resumed.
- Android: calling `performDeepLinking` for a link that opened the app delivers `onDeepLinking` twice: once from the call and once when the SDK reads the link itself.

### 6.18.0
Release date **May 20, 2026**
Release type: **Minor**

**Overview and Highlights:**

- **Version Update**: Updated iOS framework to v6.18.0, Android framework to v6.18.0
- **Plugin Update**: Updated plugin to version 6.18.0 to match iOS framework version

### 6.17.9
Release date **May 20, 2026**
Release type: **Minor**

**Overview and Highlights:**

- **New API**: Added `logAdRevenue` method for logging ad revenue from mediation networks (Android and iOS)

**New APIs:**
- `logAdRevenue()` - Logs ad revenue events with mediation network, monetization network, currency, and revenue amount. Supports 14 mediation networks (GoogleAdMob, IronSource, ApplovinMax, Fyber, Appodeal, Admost, Topon, Tradplus, Yandex, ChartBoost, Unity, ToponPte, Custom, DirectMonetization)

### 6.17.8
Release date **January 7, 2026**
Release type: **Minor**

**Overview and Highlights:**

- **Version Update**: Updated iOS framework to v6.17.8, Android framework to v6.17.5
- **Plugin Update**: Updated plugin to version 6.17.8 to match iOS framework version
- **New API**: Added `ValidateAndLogInAppPurchase` method for validating and logging in-app purchases using the VAL V2 flow (iOS only)

**New APIs:**
- `ValidateAndLogInAppPurchase()` - Validates and logs in-app purchases using the updated VAL V2 flow (iOS only)

### 6.17.7
Release date **October 22, 2025**
Release type: **Minor**

**Overview and Highlights:**

- **Version Update**: Updated iOS framework to v6.17.7
- **Plugin Update**: Updated plugin to version 6.17.7 to match iOS framework version

### 6.17.5
Release date **September 4, 2025**
Release type: **Minor**

**Overview and Highlights:**

- **Version Update**: Updated SDK version on Android to v6.17.3 and iOS to v6.17.5
- **New Android API**: Added `disableAppSetId()` method to disable AppSetId collection on Android platforms

**New APIs:**
- `disableAppSetId()` - Disables AppSetId collection on Android (Android only)

### 1.0.0
Release date **May 2019**
Release type: **Major** / Minor / Hotfix

**Overview and Highlights:**

- Plugin Created!

- API
  * void afStart(String key, boolean isDebug)
  * void afSetCustomerUserId(String id)
  * void void afLogEvent(String eventName, Map<String, Object> eventValues)
  
- Android SDK to v6.4.3

- iOS SDK to v6.4.4

