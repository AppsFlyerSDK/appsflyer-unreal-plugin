// Settings-driven start of the SDK: reads Project Settings -> Plugins -> AppsFlyer SDK and runs
// the init chain, so a game that only fills in the settings works without code.

#pragma once

#include "CoreMinimal.h"
#include "RpcCore/RpcTypes.h"

class UAppsFlyerSDKSettings;

/** What the init chain needs from the settings, for the current platform. */
struct FAppsFlyerAutoInitConfig
{
	FString DevKey;
	FString AppleAppId;
	FString CurrencyCode;
	bool bDebug = false;
	bool bAutoStart = true;
	bool bEnableTCFDataCollection = false;
	bool bDisableSKAdNetwork = false;
	bool bDisableAppSetId = false;
	bool bDisableAutomaticDeferredDeepLink = false;

	/** Takes the iOS dev key on iOS when it is set, the common key otherwise. */
	static FAppsFlyerAutoInitConfig FromSettings(const UAppsFlyerSDKSettings& Settings, AppsFlyerRpc::Platform Platform);
};

namespace AppsFlyerAutoInit
{
	/**
	 * Sends, in this order: registerDeepLinkListener, registerConversionListener, enableDebug,
	 * setCurrencyCode, enableTCFDataCollection, setDisableSKAdNetwork (iOS), disableAppSetId (Android),
	 * disableAutomaticDeferredDeepLink, init, registerSessionReadyListener. With bAutoStart, start runs on every session-ready event.
	 * The core sends setPluginInfo before init on its own.
	 * Listener events go to UAppsFlyerSDKCallbacks components.
	 * Returns false and sends nothing when DevKey is empty: the game then owns the chain.
	 */
	bool Run(const FAppsFlyerAutoInitConfig& Config, AppsFlyerRpc::Platform Platform);

	/** Run() with the project settings. Called from StartupModule on Android and iOS. */
	bool RunFromProjectSettings();
}
