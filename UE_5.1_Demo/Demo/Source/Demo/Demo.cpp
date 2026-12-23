// Copyright Epic Games, Inc. All Rights Reserved.

#include "Demo.h"
#include "AfQa/AfQaAutoRun.h"
#include "AfQa/AfQaConfig.h"
#include "DemoAppsFlyerStart.h"
#include "Misc/CoreDelegates.h"
#include "Modules/ModuleManager.h"

class FDemoModule : public FDefaultGameModuleImpl
{
public:
	virtual void StartupModule() override
	{
#if PLATFORM_IOS || PLATFORM_ANDROID
		// Not here directly: in a monolithic iOS build this module can start before the AppsFlyerSDK
		// module has created its RPC client, and the call fails with not_started. After engine init
		// the client is up. The plugin does not start the SDK, so one of these two always does.
		PostEngineInitHandle = FCoreDelegates::OnPostEngineInit.AddLambda([]() {
			// A QA build (Content/AfQa/af-qa.env staged) runs the scripted auto-run for the E2E runner.
			if (AfQaConfig::IsQaBuild())
			{
				AfQaAutoRun::Start();
			}
			else
			{
				DemoAppsFlyerStart::Register();
			}
		});
#endif
	}

	virtual void ShutdownModule() override
	{
#if PLATFORM_IOS || PLATFORM_ANDROID
		FCoreDelegates::OnPostEngineInit.Remove(PostEngineInitHandle);
		DemoAppsFlyerStart::Unregister();
#endif
	}

private:
	FDelegateHandle PostEngineInitHandle;
};

IMPLEMENT_PRIMARY_GAME_MODULE(FDemoModule, Demo, "Demo");
