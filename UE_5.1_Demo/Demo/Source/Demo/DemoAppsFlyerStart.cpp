// The Demo's SDK setup, in the order a game should use:
//   1. deep-link and conversion listeners, so no early event is missed;
//   2. settings that the SDK reads at init (debug, TCF);
//   3. init;
//   4. session-ready listener, from init's completion: the iOS SDK stops the app if it is
//      registered before init has set the dev key and the Apple app ID;
//   5. on every session-ready (after init, and on each return to the foreground):
//        iOS:     ATT prompt -> answer -> start
//        Android: start
// The prompt shows once per install; later requests return the saved answer at once.
// Logs carry an [AF_ATT] prefix (start) or [AF_DeepLink] (listener events).
//
// Compiled as Objective-C++ on iOS (UnrealBuildTool passes -x objective-c++ for .cpp), without ARC.

#include "DemoAppsFlyerStart.h"

#include "AppsFlyerRpcHelpers.h"
#include "Async/Async.h"
#include "Generated/AppsFlyerApi.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/CoreDelegates.h"
#include "Sdk7ApiTile.h"

#if PLATFORM_IOS
#import <AppTrackingTransparency/AppTrackingTransparency.h>
#import <UIKit/UIKit.h>
#endif

namespace
{
	const TCHAR* ConfigSection = TEXT("AppsFlyerDemo");

	// One start per foreground cycle: set when the flow begins, cleared when the app goes to the background.
	bool GStartRequested = false;
	FDelegateHandle GBackgroundHandle;

#if PLATFORM_IOS
	const TCHAR* AttStatusName(ATTrackingManagerAuthorizationStatus Status)
	{
		switch (Status)
		{
		case ATTrackingManagerAuthorizationStatusAuthorized: return TEXT("authorized");
		case ATTrackingManagerAuthorizationStatusDenied: return TEXT("denied");
		case ATTrackingManagerAuthorizationStatusRestricted: return TEXT("restricted");
		case ATTrackingManagerAuthorizationStatusNotDetermined: return TEXT("notDetermined");
		default: return TEXT("unknown");
		}
	}

	// Main thread. iOS only shows the prompt to an active app; otherwise it answers notDetermined
	// at once, so wait for the app to become active first.
	void RequestAttOnMain(TFunction<void(FString)> Done)
	{
		if ([UIApplication sharedApplication].applicationState != UIApplicationStateActive)
		{
			NSLog(@"[AF_ATT] app not active yet, waiting to show the prompt");
			__block id Observer = [[NSNotificationCenter defaultCenter]
				addObserverForName:UIApplicationDidBecomeActiveNotification
				            object:nil
				             queue:[NSOperationQueue mainQueue]
				        usingBlock:^(NSNotification*) {
					[[NSNotificationCenter defaultCenter] removeObserver:Observer];
					RequestAttOnMain(Done);
				}];
			return;
		}

		NSLog(@"[AF_ATT] requesting authorization (current: %@)",
		      [NSString stringWithUTF8String:TCHAR_TO_UTF8(AttStatusName(ATTrackingManager.trackingAuthorizationStatus))]);
		[ATTrackingManager requestTrackingAuthorizationWithCompletionHandler:^(ATTrackingManagerAuthorizationStatus Status) {
			const FString Name = AttStatusName(Status);
			AsyncTask(ENamedThreads::GameThread, [Done, Name]() { Done(Name); });
		}];
	}
#endif

	FString Value(const TMap<FString, FString>& Map, const TCHAR* Key)
	{
		const FString* Found = Map.Find(Key);
		return Found ? *Found : FString(TEXT("-"));
	}

	void OnDeepLinking(const FAppsFlyerCallbackPayload& Payload)
	{
		const FAppsFlyerDeepLinkResult Result = UAppsFlyerRpcHelpers::ParseDeepLinkResult(Payload);
		const TCHAR* Status = Result.Status == EAppsFlyerDeepLinkStatus::Found ? TEXT("FOUND")
			: Result.Status == EAppsFlyerDeepLinkStatus::Error ? TEXT("ERROR") : TEXT("NOT_FOUND");
		UE_LOG(LogSdk7Playground, Display, TEXT("[AF_DeepLink] onDeepLinking: status=%s deferred=%s deep_link_value=%s media_source=%s campaign=%s%s"),
			Status, *Value(Result.DeepLink, TEXT("is_deferred")), *Value(Result.DeepLink, TEXT("deep_link_value")),
			*Value(Result.DeepLink, TEXT("media_source")), *Value(Result.DeepLink, TEXT("campaign")),
			Result.Error.IsEmpty() ? TEXT("") : *FString::Printf(TEXT(" error=%s"), *Result.Error));
		UE_LOG(LogSdk7Playground, Display, TEXT("[AF_DeepLink] onDeepLinking payload: %s"), *Result.DeepLinkJson);
	}

	void OnConversionDataSuccess(const FAppsFlyerCallbackPayload& Payload)
	{
		const TMap<FString, FString>& Install = Payload.Data;
		UE_LOG(LogSdk7Playground, Display, TEXT("[AF_DeepLink] onConversionDataSuccess: af_status=%s is_first_launch=%s deep_link_value=%s media_source=%s campaign=%s"),
			*Value(Install, TEXT("af_status")), *Value(Install, TEXT("is_first_launch")), *Value(Install, TEXT("deep_link_value")),
			*Value(Install, TEXT("media_source")), *Value(Install, TEXT("campaign")));
		UE_LOG(LogSdk7Playground, Display, TEXT("[AF_DeepLink] onConversionDataSuccess payload: %s"), *Payload.DataJson);
	}

	void OnConversionDataFail(const FAppsFlyerCallbackPayload& Payload)
	{
		const FString* Error = Payload.Data.Find(TEXT("error"));
		UE_LOG(LogSdk7Playground, Warning, TEXT("[AF_DeepLink] onConversionDataFail: %s"), Error ? **Error : *Payload.DataJson);
	}

	// Completion that logs a failed setup step.
	TFunction<void(const FAppsFlyerResult&)> LogFailure(const TCHAR* Step)
	{
		const FString Name(Step);
		return [Name](const FAppsFlyerResult& Result) {
			if (!Result.bSuccess)
			{
				UE_LOG(LogSdk7Playground, Error, TEXT("[AF_ATT] %s failed: %s %s"), *Name, *Result.ErrorCode, *Result.ErrorMessage);
			}
		};
	}

	void StartSdk()
	{
		UE_LOG(LogSdk7Playground, Display, TEXT("[AF_ATT] calling start"));
		FAppsFlyerApi::Start(false, [](const FAppsFlyerResult& Result) {
			if (Result.bSuccess)
			{
				UE_LOG(LogSdk7Playground, Display, TEXT("[AF_ATT] start succeeded"));
			}
			else
			{
				UE_LOG(LogSdk7Playground, Error, TEXT("[AF_ATT] start failed: %s %s"), *Result.ErrorCode, *Result.ErrorMessage);
			}
		});
	}

	void OnSessionReady()
	{
		if (GStartRequested)
		{
			return;
		}
		GStartRequested = true;
		UE_LOG(LogSdk7Playground, Display, TEXT("[AF_ATT] session ready"));

#if PLATFORM_IOS
		TFunction<void(FString)> Done = [](FString Status) {
			UE_LOG(LogSdk7Playground, Display, TEXT("[AF_ATT] ATT answered: %s"), *Status);
			StartSdk();
		};
		dispatch_async(dispatch_get_main_queue(), ^{
			RequestAttOnMain(Done);
		});
#else
		StartSdk();
#endif
	}
}

FDemoAppsFlyerConfig DemoAppsFlyerStart::LoadConfig()
{
	FDemoAppsFlyerConfig Config;
	GConfig->GetString(ConfigSection, TEXT("appsFlyerDevKey"), Config.DevKey, GEngineIni);
	GConfig->GetString(ConfigSection, TEXT("appleAppID"), Config.AppleAppId, GEngineIni);
#if PLATFORM_IOS
	FString DevKeyIOS;
	GConfig->GetString(ConfigSection, TEXT("appsFlyerDevKeyIOS"), DevKeyIOS, GEngineIni);
	if (!DevKeyIOS.TrimStartAndEnd().IsEmpty())
	{
		Config.DevKey = DevKeyIOS;
	}
#endif
	Config.DevKey.TrimStartAndEndInline();
	Config.AppleAppId.TrimStartAndEndInline();
	return Config;
}

void DemoAppsFlyerStart::Register()
{
	const FDemoAppsFlyerConfig Config = LoadConfig();
	if (Config.DevKey.IsEmpty())
	{
		UE_LOG(LogSdk7Playground, Error,
		       TEXT("[AF_ATT] no dev key: set appsFlyerDevKey under [%s] in Config/<Platform>/<Platform>Engine.ini"),
		       ConfigSection);
		return;
	}

	GBackgroundHandle = FCoreDelegates::ApplicationWillEnterBackgroundDelegate.AddLambda([]() {
		GStartRequested = false;
	});

	// Calls reach the SDK in the order they are made, so the listeners are in place before init.
	FAppsFlyerApi::RegisterDeepLinkListener(&OnDeepLinking, LogFailure(TEXT("registerDeepLinkListener")));
	FAppsFlyerApi::RegisterConversionListener(&OnConversionDataSuccess, &OnConversionDataFail,
	                                          LogFailure(TEXT("registerConversionListener")));
	FAppsFlyerApi::EnableDebug(true, LogFailure(TEXT("enableDebug")));
	FAppsFlyerApi::EnableTCFDataCollection(true, LogFailure(TEXT("enableTCFDataCollection")));

	FAppsFlyerInitParams Params;
	Params.DevKey = Config.DevKey;
#if PLATFORM_IOS
	Params.SetAppId(Config.AppleAppId);
#endif
	FAppsFlyerApi::Init(Params, [](const FAppsFlyerResult& Result) {
		if (!Result.bSuccess)
		{
			UE_LOG(LogSdk7Playground, Error, TEXT("[AF_ATT] init failed: %s %s"), *Result.ErrorCode, *Result.ErrorMessage);
			return;
		}
		UE_LOG(LogSdk7Playground, Display, TEXT("[AF_ATT] init succeeded"));
		FAppsFlyerApi::RegisterSessionReadyListener(
			[](const FAppsFlyerCallbackPayload&) { OnSessionReady(); },
			[](const FAppsFlyerResult& Registered) {
				if (!Registered.bSuccess)
				{
					UE_LOG(LogSdk7Playground, Error, TEXT("[AF_ATT] registerSessionReadyListener failed: %s %s"),
						*Registered.ErrorCode, *Registered.ErrorMessage);
					return;
				}
				// The session may have become ready before the listener was in place.
				FAppsFlyerApi::IsSessionReady([](const FAppsFlyerBoolResult& Ready) {
					if (Ready.bSuccess && Ready.Value)
					{
						OnSessionReady();
					}
				});
			});
	});
}

void DemoAppsFlyerStart::Unregister()
{
	FCoreDelegates::ApplicationWillEnterBackgroundDelegate.Remove(GBackgroundHandle);
}
