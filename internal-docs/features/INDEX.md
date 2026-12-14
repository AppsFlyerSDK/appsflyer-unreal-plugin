# AppsFlyer Unreal Plugin — Feature Catalog Index

28 catalogued features across 6 categories. One is `deprecated` (F-014). See `DIAGRAM.md` for the dependency and startup diagrams and the dependency table, and `TEMPLATE.md` for the entry format.

> **Verification status:** Every entry was built on **2026-12-14** from the `development` branch (plugin 6.18.0, `af-android-sdk` 6.18.0, `AppsFlyerLib.framework` 6.18.0) by reading the module sources (`AppsFlyerSDK/Source/AppsFlyerSDK`), the Android UPL file, the iOS Objective-C++ sources, `AppsFlyerSDK.Build.cs`, the `.uplugin`, `docs/` and the demo project. The native SDKs are Maven / binary dependencies, so call chains stop at the `AppsFlyerLib` call. `last_verified` records a source audit, not proof of device behavior: this repository has **no automated tests and no CI build**, so every entry's Tests section says so. Business Purpose sections were not enriched from Notion or Jira.

> **Refresh required when PR #57 lands.** Open PR AppsFlyerSDK/appsflyer-unreal-plugin#57 (DELIVERY-137402, SDK 7 RPC migration Phase 1) adds a schema-generated RPC surface (`UAppsFlyerSDKLibrary` Blueprint functions in category `AppsFlyer|SDK 7`, `FAppsFlyerApi` C++ entry points returning `TAppsFlyerTask`, `Private/RpcCore`, `Private/RpcUnreal`), hooks `AppsFlyerRpcUnreal::Startup()/Shutdown()` into the module, adds a `Json` dependency and replaces `WhitelistPlatforms` with `PlatformAllowList: [IOS, Mac]`. Its transport is still a stub (native bridges come in Phase 2), and the SDK 6 classes catalogued here stay in place. When it merges, re-run `.claude/prompts/generate-feature-catalog.md`: at minimum F-001 (startup), F-003 (Android bridge, to be replaced by the RPC transport), F-005 (callback delivery), F-006 (plugin info is sent before `init` by the RPC core), F-023/F-024 (deep-link result parsing) and F-028 (descriptor) change, and the 80 Unreal-visible RPC methods will need new entries.

---

## sdkCore

Module startup, settings, the Android JNI bridge, SDK start, callback delivery and SDK-level configuration.

| ID | Name | Status | Platform |
|----|------|--------|----------|
| [F-001](F-001-sdk-initialization.md) | SDK Initialization (configure at module startup) | active | both |
| [F-002](F-002-project-settings.md) | Plugin Project Settings | active | both |
| [F-003](F-003-android-jni-bridge.md) | Android JNI to GameActivity Bridge (UPL) | active | android |
| [F-004](F-004-sdk-start.md) | SDK Start (auto-start and manual start) | active | both |
| [F-005](F-005-callbacks-component.md) | Callbacks Component and Game-Thread Dispatch | active | both |
| [F-006](F-006-plugin-metadata.md) | Plugin Metadata Reporting (setPluginInfo) | active | both |
| [F-007](F-007-debug-logging.md) | Debug Logging | active | both |

## privacyAndIdentity

User and device identifiers, consent and privacy opt-outs.

| ID | Name | Status | Platform |
|----|------|--------|----------|
| [F-008](F-008-customer-user-id.md) | Customer User ID | active | both |
| [F-009](F-009-appsflyer-uid.md) | AppsFlyer UID | active | both |
| [F-010](F-010-advertising-identifier.md) | Advertising Identifier (IDFA) | active | ios |
| [F-011](F-011-att-wait-timeout.md) | ATT Wait Timeout | active | ios |
| [F-012](F-012-tcf-data-collection.md) | TCF Data Collection | active | both |
| [F-013](F-013-manual-consent.md) | Manual Consent (SetConsentData) | active | both |
| [F-014](F-014-legacy-gdpr-consent.md) | Legacy GDPR Consent (deprecated) | deprecated | both |
| [F-015](F-015-android-app-set-id-opt-out.md) | Android App Set ID Opt-Out | active | android |

## measurement

In-app events, ad revenue, payload enrichment, uninstall and SKAdNetwork.

| ID | Name | Status | Platform |
|----|------|--------|----------|
| [F-016](F-016-in-app-events.md) | In-App Event Logging | active | both |
| [F-017](F-017-ad-revenue.md) | Ad Revenue Logging | active | both |
| [F-018](F-018-additional-data.md) | Additional Custom Data | active | both |
| [F-019](F-019-currency-code.md) | Currency Code (iOS setting) | active | ios |
| [F-020](F-020-uninstall-measurement.md) | Uninstall Measurement (push token) | active | both |
| [F-021](F-021-skadnetwork-control.md) | SKAdNetwork Control (iOS) | active | ios |

## purchaseValidation

Server-side validation of store purchases.

| ID | Name | Status | Platform |
|----|------|--------|----------|
| [F-022](F-022-validate-and-log-purchase.md) | Validate and Log In-App Purchase (VAL V2) | active | ios |

## deepLinking

Install conversion data, app-open attribution and URL handling.

| ID | Name | Status | Platform |
|----|------|--------|----------|
| [F-023](F-023-install-conversion-data.md) | Install Conversion Data (deferred deep linking) | active | both |
| [F-024](F-024-app-open-attribution.md) | App Open Attribution (direct deep linking) | active | both |
| [F-025](F-025-ios-url-open-handling.md) | iOS URL Open Handling | active | ios |

## buildAndPackaging

UnrealBuildTool rules, UPL Gradle/manifest injection, the iOS framework and the plugin descriptor.

| ID | Name | Status | Platform |
|----|------|--------|----------|
| [F-026](F-026-ios-framework-build-rules.md) | iOS Framework and Build Rules | active | ios |
| [F-027](F-027-android-gradle-manifest.md) | Android Gradle Dependencies and Manifest (UPL) | active | android |
| [F-028](F-028-plugin-descriptor-distribution.md) | Plugin Descriptor, Versioning and Distribution | active | both |

---

## Public API → feature

Every public `UAppsFlyerSDKBlueprint` method (`AppsFlyerSDK/Source/AppsFlyerSDK/Public/AppsFlyerSDKBlueprint.h`), callback delegate and setting.

| C++ symbol | Blueprint node / location | Feature |
|---|---|---|
| `configure()` (C++ only, called by `StartupModule`) | — | F-001 |
| `start()` | AppsFlyerSDK start | F-004 |
| `logEvent(FString, TMap<FString,FString>)` | AppsFlyerSDK log event via Blueprint Map Node | F-016 |
| `setCustomerUserId(FString)` | AppsFlyerSDK to set customer user id | F-008 |
| `getAppsFlyerUID()` | AppsFlyerSDK unique id | F-009 |
| `advertisingIdentifier()` | AppsFlyerSDK advertising identifier | F-010 |
| `waitForATTUserAuthorizationWithTimeoutInterval(int)` | AppsFlyerSDK wait for user authorization | F-011 |
| `setRemoteNotificationsToken(const TArray<uint8>&)` | Set AppsFlyerSDK Remote Notifications Token | F-020 |
| `setAdditionalData(TMap<FString,FString>)` | AppsFlyerSDK add custom data to events in the payload | F-018 |
| `SetConsentForNonGDPRUser()` (deprecated) | AppsFlyerConsent For *Non GDPR* User | F-014 |
| `SetConsentForGDPRUser(bool, bool)` (deprecated) | AppsFlyerConsent For *GDPR* User | F-014 |
| `SetConsentData(EAFBooleanState x4)` | Set Consent Data | F-013 |
| `SetConsentDataTOptional(TOptional<bool> x4)` (C++ only) | — | F-013 |
| `ValidateAndLogInAppPurchase(FAFSDKPurchaseDetails, TMap)` | Validate And Log In App Purchase | F-022 |
| `logAdRevenue(FAFAdRevenueData, TMap)` | Log Ad Revenue | F-017 |
| `UAppsFlyerSDKCallbacks::OnConversionDataReceived` | AppsFlyer SDKCallbacks component event | F-023, F-005 (iOS app-open data also lands here, see F-024) |
| `UAppsFlyerSDKCallbacks::OnConversionDataRequestFailure` | component event | F-023 (Android only) |
| `UAppsFlyerSDKCallbacks::OnAppOpenAttribution` | component event | F-024 (never broadcast) |
| `UAppsFlyerSDKCallbacks::OnAppOpenAttributionFailure` | component event | F-024 (never broadcast) |
| `UAppsFlyerSDKCallbacks::OnValidateAndLogInAppPurchaseComplete` | component event | F-022 |
| `UAppsFlyerSDKSettings` (`appsFlyerDevKey`, `appsFlyerDevKeyIOS`, `appleAppID`) | Project Settings | F-002, F-001 |
| `UAppsFlyerSDKSettings::bIsDebug` | Project Settings | F-007 |
| `UAppsFlyerSDKSettings::bEnableAutoStart` | Project Settings | F-004 |
| `UAppsFlyerSDKSettings::bEnableTCFDataCollection` | Project Settings | F-012 |
| `UAppsFlyerSDKSettings::bDisableAppSetId` | Project Settings | F-015 |
| `UAppsFlyerSDKSettings::currencyCode` | Project Settings | F-019 |
| `UAppsFlyerSDKSettings::bDisableSKAdNetwork` | Project Settings | F-021 |

Public types: `EAFBooleanState` (F-013), `EAFPurchaseType`, `EAFValidateAndLogStatus`, `FAFSDKPurchaseDetails`, `FAppsFlyerPurchaseResponse` (F-022), `EAFMediationNetwork`, `FAFAdRevenueData` (F-017), `FAppsFlyerConversionData` (F-023). Module class `FAppsFlyerSDK` and log categories `LogAppsFlyerSDK` / `LogAppsFlyerSDKBlueprint` belong to F-001 / F-007.

Platforms: there is no Windows, Mac, Linux, console, Steam, Epic or Meta Quest path. On every platform other than Android and iOS (including the Editor) all API calls compile to no-ops, getters return placeholder strings, and `ValidateAndLogInAppPurchase` reports `Platform not supported`.

Not catalogued: the demo project `UE_5.1_Demo/Demo` (a sample app, not a plugin capability; it exercises F-013, F-017, F-022 and auto-start) and the `.github/` issue-bot workflows.
