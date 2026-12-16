# Migration guide: plugin 6.x to 7.1

Plugin 7.1 moves to AppsFlyer SDK 7. The game no longer calls the native SDKs through hand-written wrappers. It calls a generated API that covers every SDK 7 method on both platforms, through the AppsFlyer RPC bridge.

## What stays

- **Project settings**: the same page and the same `DefaultEngine.ini` keys, so your values carry over. New: **AppsFlyer Dev Key IOS**, **Disable AppSetId collection** and **Disable automatic deferred deep link**.
- **Settings start**: with a dev key set, the SDK still starts with no code.
- **`UAppsFlyerSDKCallbacks`**: `OnConversionDataReceived` and `OnConversionDataRequestFailure` are unchanged.

## What changes

| | 6.x | 7.1 |
| --- | --- | --- |
| API | `UAppsFlyerSDKBlueprint`: 13 functions | `FAppsFlyerApi` (C++) and `UAppsFlyerSDKLibrary` (Blueprint, **AppsFlyer \| SDK 7**): 80 methods |
| Results | Synchronous return values (`getAppsFlyerUID` returned `FString`) | Every call is asynchronous and completes on the game thread |
| Deep links | `OnAppOpenAttribution` / `OnAppOpenAttributionFailure` | `OnDeepLinking` with `FAppsFlyerDeepLinkResult` (Unified Deep Linking) |
| Purchase validation result | `OnValidateAndLogInAppPurchaseComplete` on the component | The completion of the `validateAndLogInAppPurchase` call |
| ATT | `waitForATTUserAuthorizationWithTimeoutInterval` | Turn off auto start and call `start` after the prompt ([iOS](iOS.md#app-tracking-transparency)) |
| Auto start | `start` at launch | `start` on each session-ready event: at launch and on each return to the foreground |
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

**Direct deep link**

Bind **On Deep Linking** on the `AppsFlyerSDKCallbacks` component instead of **On App Open Attribution**. Read `deep_link_value` from `Result.DeepLink` when `Result.Status` is `Found`. See [Deep linking](deeplink.md).

## Checklist

1. Replace the plugin folder, then regenerate project files and rebuild.
2. Replace the 6.x Blueprint nodes and C++ calls (table above).
3. Move deep-link handling to `OnDeepLinking`.
4. iOS with ATT: turn off auto start and call `start` after the prompt.
5. Android with a custom Gradle setup: check that `art.af-sdk.io` is reachable ([Android](Android.md#custom-gradle-setups)).
6. Check on a device that the install, sessions, conversion data and deep links arrive (with **Is Debug** on, look for the SDK's launch request in the logs).
