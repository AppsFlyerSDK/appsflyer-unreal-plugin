# Migration guide: plugin 6.x to 7.1

Plugin 7.1 moves to AppsFlyer SDK 7. The game no longer calls the native SDKs through hand-written wrappers. It calls a generated API that covers every SDK 7 method on both platforms, through the AppsFlyer RPC bridge.

## The plugin no longer starts the SDK

In 6.x, a dev key in **Project Settings > Plugins > AppsFlyer SDK** was enough: the plugin started the SDK at launch, and the `AppsFlyerSDKCallbacks` component received conversion data. In 7.1 your game owns the setup, as in the other AppsFlyer SDK 7 plugins:

- **Project settings page**: removed. The `[/Script/AppsFlyerSDK.AppsFlyerSDKSettings]` section in `DefaultEngine.ini` is no longer read. Pass the dev key and Apple app ID to `init`, and make the calls that replace the other settings (table below).
- **`UAppsFlyerSDKCallbacks` component**: removed. Register the conversion and deep-link listeners yourself.

**If you only set a dev key in 6.x and add no code, the SDK does not start after the update.** No install, session or conversion data is reported, and the build gives no error. Add the setup from [Integration](BasicIntegration.md) before you ship.

| 6.x setting | 7.1 call, before `init` |
| --- | --- |
| AppsFlyer Dev Key, AppsFlyer Dev Key IOS | `FAppsFlyerInitParams::DevKey` |
| Apple App ID | `FAppsFlyerInitParams::SetAppId` (iOS) |
| Is Debug | `enableDebug(true)` |
| Currency Code | `setCurrencyCode` |
| Disable SKAdNetwork | `setDisableSKAdNetwork(true)` (iOS) |
| Instruct the SDK to collect the TCF data | `enableTCFDataCollection(true)` |
| Disable AppSetId collection | `disableAppSetId` (Android) |
| Automatically start the AppsFlyer SDK | `start` in your `registerSessionReadyListener` callback |

| 6.x component event | 7.1 listener |
| --- | --- |
| `OnConversionDataReceived` (`InstallData`) | `registerConversionListener`, success callback: `Payload.Data` holds the same members |
| `OnConversionDataRequestFailure` | `registerConversionListener`, failure callback: `Payload.Data["error"]` |
| `OnAppOpenAttribution` / `OnAppOpenAttributionFailure` | `registerDeepLinkListener` with `ParseDeepLinkResult` (Unified Deep Linking) |

## What changes

| | 6.x | 7.1 |
| --- | --- | --- |
| API | `UAppsFlyerSDKBlueprint`: 13 functions | `FAppsFlyerApi` (C++) and `UAppsFlyerSDKLibrary` (Blueprint, **AppsFlyer \| SDK 7**): 80 methods |
| Results | Synchronous return values (`getAppsFlyerUID` returned `FString`) | Every call is asynchronous and completes on the game thread |
| Deep links | `OnAppOpenAttribution` / `OnAppOpenAttributionFailure` | `registerDeepLinkListener`, parsed with `ParseDeepLinkResult` into `FAppsFlyerDeepLinkResult` (Unified Deep Linking) |
| Purchase validation result | `OnValidateAndLogInAppPurchaseComplete` on the component | The completion of the `validateAndLogInAppPurchase` call |
| ATT | `waitForATTUserAuthorizationWithTimeoutInterval` | Call `start` after the prompt ([iOS](iOS.md#app-tracking-transparency)) |
| Start | The plugin called `start` at launch | Your game calls `start` on each session-ready event: at launch and on each return to the foreground |
| Engine | UE 4 and 5 | UE 5.7 (other 5.x versions not verified yet) |
| Android | Maven Central | Also `https://art.af-sdk.io/android/maven/` (added by the plugin) |
| iOS | Static `AppsFlyerLib` | Dynamic `AppsFlyerLib` and `AppsFlyerRPC`, embedded with their privacy manifests; iOS 15.0+ |

Blueprints that use 6.x nodes show them as missing after the update. Replace each one with the SDK 7 node from the table below. For a call whose result the graph waits for (the AppsFlyer ID, a purchase validation), use the async node: it continues from **On Success** or **On Failure**, so the graph reads like the 6.x one ([API: async Blueprint nodes](API.md#async-blueprint-nodes)).

## API mapping

| 6.x (`UAppsFlyerSDKBlueprint`) | 7.1 Blueprint node | 7.1 C++ (`FAppsFlyerApi::`) |
| --- | --- | --- |
| `start()` | `start`, or `start (async)` | `Start(bAwaitResponse = false)` |
| `logEvent(eventName, values)` | `logEvent` | `LogEvent(FAppsFlyerLogEventParams)` (`EventName`, `EventValues` or `EventValuesJson`, `bAwaitResponse`) |
| `setCustomerUserId(id)` | `setCustomerUserId` | `SetCustomerUserId(Id)` |
| `getAppsFlyerUID()` → `FString` | `getAppsFlyerUID (async)`: **On Success** with `Value` | `GetAppsFlyerUID(OnComplete)` |
| `advertisingIdentifier()` | none | none: SDK 7 has no method for it |
| `waitForATTUserAuthorizationWithTimeoutInterval(t)` | none | none: delay `start` instead |
| `setRemoteNotificationsToken(TArray<uint8>)` | `updateServerUninstallToken` | `UpdateServerUninstallToken(FString)`: on iOS, the token hex-encoded |
| `setAdditionalData(map)` | `setAdditionalData` | `SetAdditionalData(FAppsFlyerSetAdditionalDataParams)` |
| `SetConsentForGDPRUser(dataUsage, adsPersonalization)` | `setConsentData` | `SetConsentData` with `bIsUserSubjectToGDPR = true` and the consent fields |
| `SetConsentForNonGDPRUser()` | `setConsentData` | `SetConsentData` with `bIsUserSubjectToGDPR = false` |
| `SetConsentData(...)`, `SetConsentDataTOptional(...)` | `setConsentData` | `SetConsentData(FAppsFlyerSetConsentDataParams)`; optional fields have `SetHas…` setters |
| `ValidateAndLogInAppPurchase(...)` | `validateAndLogInAppPurchase (async)`: the result replaces `OnValidateAndLogInAppPurchaseComplete` | `ValidateAndLogInAppPurchase(FAppsFlyerValidateAndLogInAppPurchaseParams)` |
| `logAdRevenue(...)` | `logAdRevenue` | `LogAdRevenue(FAppsFlyerLogAdRevenueParams)` |

## Examples

**Get the AppsFlyer ID**

```cpp
// 6.x
FString Uid = UAppsFlyerSDKBlueprint::getAppsFlyerUID();

// 7.1
FAppsFlyerApi::GetAppsFlyerUID([](const FAppsFlyerStringResult& Result) {
	if (Result.bSuccess && Result.bHasValue)
	{
		const FString Uid = Result.Value;
	}
});
```

**iOS uninstall token**

```cpp
// 6.x
UAppsFlyerSDKBlueprint::setRemoteNotificationsToken(Token);

// 7.1 (BytesToHex is declared in Containers/UnrealString.h)
FAppsFlyerApi::UpdateServerUninstallToken(BytesToHex(Token.GetData(), Token.Num()));
```

**Conversion data**

```cpp
// 6.x: bound on the AppsFlyerSDKCallbacks component
void AMyActor::OnConversionData(const FAppsFlyerConversionData& Data) { Data.InstallData["af_status"]; }

// 7.1: registered before init
FAppsFlyerApi::RegisterConversionListener(
	[](const FAppsFlyerCallbackPayload& Data) { Data.Data.FindRef(TEXT("af_status")); },
	[](const FAppsFlyerCallbackPayload& Error) { Error.Data.FindRef(TEXT("error")); });
```

**Direct deep link**

Register a deep-link listener instead of binding **On App Open Attribution**. Parse the payload with **Parse Deep Link Result** and read `deep_link_value` from `Result.DeepLink` when `Result.Status` is `Found`. See [Deep linking](deeplink.md).

## Checklist

1. Replace the plugin folder, then regenerate project files and rebuild.
2. Add the SDK setup to your game: listeners, the calls that replace your 6.x settings, `init`, and `start` on session ready ([Integration](BasicIntegration.md)).
3. Remove the `AppsFlyerSDKCallbacks` component from your actors and move its handlers to the listeners.
4. Replace the 6.x Blueprint nodes and C++ calls (table above).
5. Move deep-link handling to `registerDeepLinkListener`.
6. iOS with ATT: call `start` after the prompt.
7. Android with a custom Gradle setup: check that `art.af-sdk.io` is reachable ([Android](Android.md#custom-gradle-setups)).
8. Check on a device that the install, sessions, conversion data and deep links arrive (with `enableDebug(true)`, look for the SDK's launch request in the logs).
