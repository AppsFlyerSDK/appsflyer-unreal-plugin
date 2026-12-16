#include "Settings/AppsFlyerAutoInit.h"

#include "AppsFlyerSDK.h"
#include "AppsFlyerSDKSettings.h"
#include "Generated/AppsFlyerApi.h"
#include "RpcCore/RpcClient.h"
#include "RpcUnreal/AppsFlyerRpcUnreal.h"
#include "Settings/AppsFlyerCallbacksRouter.h"

namespace
{
	// Completion that logs a failed step of the chain.
	TFunction<void(const FAppsFlyerResult&)> AfLogFailure(const TCHAR* Step)
	{
		const FString Name(Step);
		return [Name](const FAppsFlyerResult& Result) {
			if (!Result.bSuccess)
			{
				UE_LOG(LogAppsFlyerSDK, Warning, TEXT("[SDK7] Auto-init: %s failed: %s %s"), *Name, *Result.ErrorCode,
				       *Result.ErrorMessage);
			}
		};
	}
}

FAppsFlyerAutoInitConfig FAppsFlyerAutoInitConfig::FromSettings(const UAppsFlyerSDKSettings& Settings,
                                                                AppsFlyerRpc::Platform Platform)
{
	FAppsFlyerAutoInitConfig Config;
	const bool bIOS = Platform == AppsFlyerRpc::Platform::Ios;
	const FString IOSKey = Settings.appsFlyerDevKeyIOS.TrimStartAndEnd();
	Config.DevKey = bIOS && !IOSKey.IsEmpty() ? IOSKey : Settings.appsFlyerDevKey.TrimStartAndEnd();
	Config.AppleAppId = Settings.appleAppID.TrimStartAndEnd();
	Config.CurrencyCode = Settings.currencyCode.TrimStartAndEnd();
	Config.bDebug = Settings.bIsDebug;
	Config.bAutoStart = Settings.bEnableAutoStart;
	Config.bEnableTCFDataCollection = Settings.bEnableTCFDataCollection;
	Config.bDisableSKAdNetwork = Settings.bDisableSKAdNetwork;
	Config.bDisableAppSetId = Settings.bDisableAppSetId;
	Config.bDisableAutomaticDeferredDeepLink = Settings.bDisableAutomaticDeferredDeepLink;
	return Config;
}

namespace AppsFlyerAutoInit
{
	bool Run(const FAppsFlyerAutoInitConfig& Config, AppsFlyerRpc::Platform Platform)
	{
		if (Config.DevKey.IsEmpty())
		{
			UE_LOG(LogAppsFlyerSDK, Log, TEXT("[SDK7] Auto-init skipped: no dev key in the AppsFlyer SDK settings"));
			return false;
		}
		const bool bIOS = Platform == AppsFlyerRpc::Platform::Ios;
		if (bIOS && Config.AppleAppId.IsEmpty())
		{
			UE_LOG(LogAppsFlyerSDK, Warning, TEXT("[SDK7] Auto-init: Apple App ID is empty; init will fail on iOS"));
		}

		// Calls go to the native side in the order they are made (one serial worker),
		// so the listeners are in place before init.
		FAppsFlyerApi::RegisterDeepLinkListener(&AppsFlyerCallbacksRouter::OnDeepLinking,
		                                        AfLogFailure(TEXT("registerDeepLinkListener")));
		FAppsFlyerApi::RegisterConversionListener(&AppsFlyerCallbacksRouter::OnConversionDataSuccess,
		                                          &AppsFlyerCallbacksRouter::OnConversionDataFail,
		                                          AfLogFailure(TEXT("registerConversionListener")));
		FAppsFlyerApi::EnableDebug(Config.bDebug, AfLogFailure(TEXT("enableDebug")));
		if (!Config.CurrencyCode.IsEmpty())
		{
			FAppsFlyerApi::SetCurrencyCode(Config.CurrencyCode, AfLogFailure(TEXT("setCurrencyCode")));
		}
		if (Config.bEnableTCFDataCollection)
		{
			FAppsFlyerApi::EnableTCFDataCollection(true, AfLogFailure(TEXT("enableTCFDataCollection")));
		}
		if (bIOS && Config.bDisableSKAdNetwork)
		{
			FAppsFlyerApi::SetDisableSKAdNetwork(true, AfLogFailure(TEXT("setDisableSKAdNetwork")));
		}
		if (!bIOS && Config.bDisableAppSetId)
		{
			FAppsFlyerApi::DisableAppSetId(AfLogFailure(TEXT("disableAppSetId")));
		}
		// The SDK reads this flag at init, so it must go before init on every launch.
		if (Config.bDisableAutomaticDeferredDeepLink)
		{
			FAppsFlyerApi::DisableAutomaticDeferredDeepLink(AfLogFailure(TEXT("disableAutomaticDeferredDeepLink")));
		}

		FAppsFlyerInitParams InitParams;
		InitParams.DevKey = Config.DevKey;
		if (bIOS)
		{
			InitParams.SetAppId(Config.AppleAppId);
		}
		FAppsFlyerApi::Init(InitParams, [](const FAppsFlyerResult& Result) {
			if (Result.bSuccess)
			{
				UE_LOG(LogAppsFlyerSDK, Log, TEXT("[SDK7] Auto-init: init succeeded"));
			}
			else
			{
				UE_LOG(LogAppsFlyerSDK, Error, TEXT("[SDK7] Auto-init: init failed: %s %s"), *Result.ErrorCode,
				       *Result.ErrorMessage);
			}
		});

		// Session ready fires after init and again when the app returns to the foreground.
		const bool bAutoStart = Config.bAutoStart;
		FAppsFlyerApi::RegisterSessionReadyListener(
			[bAutoStart](const FAppsFlyerCallbackPayload&) {
				if (bAutoStart)
				{
					FAppsFlyerApi::Start(false, AfLogFailure(TEXT("start")));
				}
			},
			AfLogFailure(TEXT("registerSessionReadyListener")));

		UE_LOG(LogAppsFlyerSDK, Log, TEXT("[SDK7] Auto-init queued (debug %d, auto-start %d)"), Config.bDebug ? 1 : 0,
		       bAutoStart ? 1 : 0);
		return true;
	}

	bool RunFromProjectSettings()
	{
		const std::shared_ptr<AppsFlyerRpc::RpcClient> Client = AppsFlyerRpcUnreal::GetClient();
		const UAppsFlyerSDKSettings* Settings = GetDefault<UAppsFlyerSDKSettings>();
		if (!Client || !Settings)
		{
			return false;
		}
		const AppsFlyerRpc::Platform Platform = Client->platform();
		return Run(FAppsFlyerAutoInitConfig::FromSettings(*Settings, Platform), Platform);
	}
}
