// On every session-ready (after init, and on each return to the foreground):
//   iOS:     ATT prompt -> answer -> start
//   Android: start
// The prompt shows once per install; later requests return the saved answer at once.
// Logs carry an [AF_ATT] prefix.
//
// Compiled as Objective-C++ on iOS (UnrealBuildTool passes -x objective-c++ for .cpp), without ARC.

#include "DemoAppsFlyerStart.h"

#include "Async/Async.h"
#include "Generated/AppsFlyerApi.h"
#include "Misc/CoreDelegates.h"
#include "Sdk7ApiTile.h"

#if PLATFORM_IOS
#import <AppTrackingTransparency/AppTrackingTransparency.h>
#import <UIKit/UIKit.h>
#endif

namespace
{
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

void DemoAppsFlyerStart::Register()
{
	GBackgroundHandle = FCoreDelegates::ApplicationWillEnterBackgroundDelegate.AddLambda([]() {
		GStartRequested = false;
	});

	FAppsFlyerApi::RegisterSessionReadyListener(
		[](const FAppsFlyerCallbackPayload&) { OnSessionReady(); },
		[](const FAppsFlyerResult& Result) {
			if (!Result.bSuccess)
			{
				UE_LOG(LogSdk7Playground, Error, TEXT("[AF_ATT] registerSessionReadyListener failed: %s %s"),
				       *Result.ErrorCode, *Result.ErrorMessage);
				return;
			}
			UE_LOG(LogSdk7Playground, Display, TEXT("[AF_ATT] session-ready listener registered"));
			// The session may have become ready before this listener replaced the auto-init one.
			FAppsFlyerApi::IsSessionReady([](const FAppsFlyerBoolResult& Ready) {
				if (Ready.bSuccess && Ready.Value)
				{
					OnSessionReady();
				}
			});
		});
}

void DemoAppsFlyerStart::Unregister()
{
	FCoreDelegates::ApplicationWillEnterBackgroundDelegate.Remove(GBackgroundHandle);
}
