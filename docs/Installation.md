---
title: Installation
category: 5f9705393c689a065c409b23
parentDoc: 651333ca92aa30003d84d423
order: 1
hidden: true
slug: ue-installation
---

# Installation

## Requirements

| | |
| --- | --- |
| Unreal Engine | 5.7 (developed and tested on it; other 5.x versions are not verified yet) |
| Android | The minimum API level of your engine (UE 5.7: API 26). The AppsFlyer SDK itself supports API 21+. |
| iOS | iOS 15.0+. Xcode in the range your engine supports (tested with Xcode 26.4 and UE 5.7). |
| Native SDKs | AppsFlyer Android SDK 7.1.0 (BOM) and iOS `AppsFlyerLib` 7.1.0, with the AppsFlyer RPC bridge 7.1.0 |

## Add the plugin

1. In your project's root directory, create a **Plugins** directory.
2. Copy the **AppsFlyerSDK** folder into it:

   ```
   MyProject
   ├── MyProject.uproject
   └── Plugins
       └── AppsFlyerSDK
           └── AppsFlyerSDK.uplugin
   ```

3. Enable the plugin under **Edit > Plugins**, or add it to the `.uproject`:

   ```json
   "Plugins": [
     { "Name": "AppsFlyerSDK", "Enabled": true }
   ]
   ```

4. To call the SDK from C++, add the module to your game's `Build.cs`:

   ```csharp
   PublicDependencyModuleNames.AddRange(new string[] { "AppsFlyerSDK" });
   ```

The native SDKs come with the plugin, so no other download is needed:

- **Android**: Gradle fetches the AppsFlyer SDK when the APK is built. Android SDK 7.1.0 and later are published only to `https://art.af-sdk.io/android/maven/`, not to Maven Central. The plugin adds that repository to the generated `build.gradle`.
- **iOS**: the `AppsFlyerLib` and `AppsFlyerRPC` frameworks ship inside the plugin. They are embedded in the app's `Frameworks` folder together with their privacy manifests.

Next: [Integration](BasicIntegration.md), then the [Android](Android.md) and [iOS](iOS.md) guides.
