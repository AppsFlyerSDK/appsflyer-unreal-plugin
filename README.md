---
title: Unreal mobile plugin
category: 6446526dddf659006c7ea807
order: 8
hidden: true
slug: unreal-plugin
---

> Link to repository
> [GitHub](https://github.com/AppsFlyerSDK/appsflyer-unreal-plugin)


<img src="./docs/ScreenShots/ue_logo.png"  width="400">



# Unreal AppsFlyer Plugin

v7.1.0

AppsFlyer SDK 7 for Unreal Engine on Android and iOS: Android SDK 7.1.0 and iOS `AppsFlyerLib` 7.1.0, through the AppsFlyer RPC bridge. Developed and tested on Unreal Engine 5.7.

🛠 In order for us to provide optimal support, please contact AppsFlyer support through the Customer Assistant Chatbot for assistance with troubleshooting issues or product guidance. </br>
To do so, please follow [this article](https://support.appsflyer.com/hc/en-us/articles/23583984402193-Using-the-Customer-Assistant-Chatbot)

## Table of contents

- [This plugin is built for](#plugin-build-for)
- [Start here](#start-here)
- [Sample app](#sample-app)

## <a id="plugin-build-for"> This plugin is built for

- **Unreal Engine**: 5.7 (other 5.x versions are not verified yet)
- **Android**: AppsFlyer Android SDK **7.1.0** (BOM) with the AppsFlyer plugin bridge 7.1.0. Minimum API level: your engine's (UE 5.7: API 26)
- **iOS**: `AppsFlyerLib` **7.1.0** with `AppsFlyerRPC` 7.1.0. Minimum iOS **15.0**

## <a id="start-here"> 🚀 Start here

| If you need… | Read |
| --- | --- |
| **Install the plugin** | [Installation](/docs/Installation.md) |
| **Start the SDK and receive conversion data** | [Integration](/docs/BasicIntegration.md) |
| **Android setup** | [Android](/docs/Android.md) ([integration checklist](/docs/Android.md#integration-checklist)) |
| **iOS setup**: App Tracking Transparency, Universal Links | [iOS](/docs/iOS.md) ([integration checklist](/docs/iOS.md#integration-checklist)) |
| **Deep linking** (OneLink, Unified Deep Linking) | [Deep linking](/docs/deeplink.md) |
| **Log in-app events** | [API: in-app events](/docs/API.md#in-app-events) |
| **Uninstall measurement** | [API: uninstall measurement](/docs/API.md#uninstall-measurement) |
| **Every method, in C++ and Blueprint** | [API reference](/docs/API.md) |
| **When to call `init` and `start`, threads, foreground** | [SDK 7 lifecycle](/docs/SDK7-Lifecycle.md) |
| **Migrate from plugin 6.x** | [Migration guide](/docs/Migration-Guide.md) |

## <a id="sample-app"> 🧪 Sample app

- [Demo](https://github.com/AppsFlyerSDK/appsflyer-unreal-plugin/tree/master/UE_5.1_Demo/Demo): an SDK 7 playground with a tile for each API call, OneLink deep links and the ATT prompt
- [QA auto-run and E2E runner](/.github/QA-E2E.md)
