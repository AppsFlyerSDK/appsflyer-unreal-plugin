// T2-UAT-01, 02, 03, 07 (delivery) and 08: the generated API and listener delivery against
// the stub transport. Run: Session Frontend -> Automation -> AppsFlyer, or
// -ExecCmds="Automation RunTests AppsFlyer".

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "AppsFlyerSDKCallbacks.h"
#include "Async/Async.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/WorldSettings.h"
#include "Generated/AppsFlyerApi.h"
#include "Tests/AppsFlyerTestEventSink.h"
#include "Tests/AppsFlyerTestUtils.h"
#include "UObject/StrongObjectPtr.h"

#include <atomic>

namespace
{
	// A game world with begun play, so UAppsFlyerSDKCallbacks components count as live.
	class FAfTestGameWorld
	{
	public:
		FAfTestGameWorld()
		{
			World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("AppsFlyerTestWorld"));
			FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
			Context.SetCurrentWorld(World);
			World->InitializeActorsForPlay(FURL());
			// No game mode here: start play the way AGameStateBase::HandleBeginPlay does.
			World->GetWorldSettings()->NotifyBeginPlay();
		}

		~FAfTestGameWorld()
		{
			// EndPlay first, as a level change does: otherwise this world's components still
			// count as live for the next test until garbage collection.
			World->EndPlay(EEndPlayReason::Quit);
			GEngine->DestroyWorldContext(World);
			World->DestroyWorld(false);
		}

		// Spawns an actor with a callbacks component bound to `Sink`. BeginPlay runs on registration.
		UAppsFlyerSDKCallbacks* SpawnCallbacks(UAppsFlyerTestEventSink* Sink)
		{
			AActor* Actor = World->SpawnActor<AActor>();
			UAppsFlyerSDKCallbacks* Component = NewObject<UAppsFlyerSDKCallbacks>(Actor);
			Component->OnConversionDataReceived.AddDynamic(Sink, &UAppsFlyerTestEventSink::OnConversion);
			Component->OnConversionDataRequestFailure.AddDynamic(Sink, &UAppsFlyerTestEventSink::OnConversionFailure);
			Component->OnDeepLinking.AddDynamic(Sink, &UAppsFlyerTestEventSink::OnDeepLink);
			Component->RegisterComponent();
			return Component;
		}

		// One frame: runs next-tick timers.
		void Tick()
		{
			++GFrameCounter;  // the timer manager ticks once per frame
			World->Tick(LEVELTICK_All, 0.016f);
		}

		UWorld* World = nullptr;
	};

	// Installs the router as the listener, as the Settings-driven start does.
	void AfRegisterRouterListeners(FAppsFlyerStubTransport& Stub)
	{
		const int32 Before = Stub.GetRequests().Num();
		FAppsFlyerApi::RegisterDeepLinkListener(&AppsFlyerCallbacksRouter::OnDeepLinking);
		FAppsFlyerApi::RegisterConversionListener(&AppsFlyerCallbacksRouter::OnConversionDataSuccess,
		                                          &AppsFlyerCallbacksRouter::OnConversionDataFail);
		AppsFlyerTests::PumpUntil([&] { return Stub.GetRequests().Num() >= Before + 2; });
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAppsFlyerApiRequestJsonTest, "AppsFlyer.Api.RequestJson", AppsFlyerTests::Flags)
bool FAppsFlyerApiRequestJsonTest::RunTest(const FString&)
{
	const std::shared_ptr<FAppsFlyerStubTransport> Stub = AppsFlyerTests::Restart(AppsFlyerRpc::Platform::Android);
	if (!TestNotNull(TEXT("stub transport"), Stub.get()))
	{
		return false;
	}

	bool bUserDone = false;
	FAppsFlyerApi::SetCustomerUserId(TEXT("user-1")).Then([&](const FAppsFlyerResult& Result) {
		TestTrue(TEXT("setCustomerUserId succeeds"), Result.bSuccess);
		bUserDone = true;
	});

	FAppsFlyerLogEventParams Event;
	Event.EventName = TEXT("af_purchase");
	Event.EventValuesJson = AppsFlyerTests::ParseObject(TEXT("{\"af_revenue\":9.99,\"af_content\":{\"id\":7}}"));
	Event.bAwaitResponse = true;
	bool bEventDone = false;
	FAppsFlyerApi::LogEvent(Event).Then([&](const FAppsFlyerResult&) { bEventDone = true; });

	Stub->SetResponse(TEXT("getAppsFlyerUID"), TEXT("{\"success\":true,\"data\":\"uid-123\"}"));
	FAppsFlyerStringResult Uid;
	bool bUidDone = false;
	FAppsFlyerApi::GetAppsFlyerUID().Then([&](const FAppsFlyerStringResult& Result) {
		Uid = Result;
		bUidDone = true;
	});

	TestTrue(TEXT("all three complete"), AppsFlyerTests::PumpUntil([&] { return bUserDone && bEventDone && bUidDone; }));

	const TSharedPtr<FJsonObject> UserParams = AppsFlyerTests::LastParams(*Stub, TEXT("setCustomerUserId"));
	if (TestTrue(TEXT("setCustomerUserId request sent"), UserParams.IsValid()))
	{
		TestEqual(TEXT("customerId"), UserParams->GetStringField(TEXT("customerId")), FString(TEXT("user-1")));
	}

	const TSharedPtr<FJsonObject> EventParams = AppsFlyerTests::LastParams(*Stub, TEXT("logEvent"));
	if (TestTrue(TEXT("logEvent request sent"), EventParams.IsValid()))
	{
		TestEqual(TEXT("eventName"), EventParams->GetStringField(TEXT("eventName")), FString(TEXT("af_purchase")));
		TestTrue(TEXT("awaitResponse"), EventParams->GetBoolField(TEXT("awaitResponse")));
		const TSharedPtr<FJsonObject>* Values = nullptr;
		if (TestTrue(TEXT("eventValues is an object"), EventParams->TryGetObjectField(TEXT("eventValues"), Values)))
		{
			TestEqual(TEXT("numbers stay numbers"), (*Values)->GetNumberField(TEXT("af_revenue")), 9.99);
			const TSharedPtr<FJsonObject>* Content = nullptr;
			TestTrue(TEXT("nesting is kept"), (*Values)->TryGetObjectField(TEXT("af_content"), Content));
		}
	}

	TestTrue(TEXT("getAppsFlyerUID has a value"), Uid.bSuccess && Uid.bHasValue);
	TestEqual(TEXT("getAppsFlyerUID value"), Uid.Value, FString(TEXT("uid-123")));

	AppsFlyerTests::RestoreDefault();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAppsFlyerApiThenGameThreadTest, "AppsFlyer.Api.ThenRunsOnGameThread", AppsFlyerTests::Flags)
bool FAppsFlyerApiThenGameThreadTest::RunTest(const FString&)
{
	const std::shared_ptr<FAppsFlyerStubTransport> Stub = AppsFlyerTests::Restart(AppsFlyerRpc::Platform::Ios);
	if (!TestNotNull(TEXT("stub transport"), Stub.get()))
	{
		return false;
	}

	// From the game thread.
	bool bDone = false;
	bool bOnGameThread = false;
	FAppsFlyerApi::GetAppsFlyerUID().Then([&](const FAppsFlyerStringResult&) {
		bOnGameThread = IsInGameThread();
		bDone = true;
	});
	TestFalse(TEXT("not completed inside the call"), bDone);
	TestTrue(TEXT("completes"), AppsFlyerTests::PumpUntil([&] { return bDone; }));
	TestTrue(TEXT("Then() runs on the game thread"), bOnGameThread);

	// From a background thread: the completion still comes back to the game thread.
	std::atomic<bool> bBackgroundDone(false);
	std::atomic<bool> bBackgroundOnGameThread(false);
	std::atomic<bool> bIssued(false);
	AsyncTask(ENamedThreads::AnyBackgroundThreadNormalTask, [&]() {
		FAppsFlyerApi::GetAppsFlyerUID([&](const FAppsFlyerStringResult&) {
			bBackgroundOnGameThread = IsInGameThread();
			bBackgroundDone = true;
		});
		bIssued = true;
	});
	TestTrue(TEXT("background call completes"), AppsFlyerTests::PumpUntil([&] { return bIssued && bBackgroundDone; }));
	TestTrue(TEXT("background call completes on the game thread"), bBackgroundOnGameThread.load());

	AppsFlyerTests::RestoreDefault();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAppsFlyerApiThenFinishedTest, "AppsFlyer.Api.ThenOnFinishedTaskIsPosted", AppsFlyerTests::Flags)
bool FAppsFlyerApiThenFinishedTest::RunTest(const FString&)
{
	const std::shared_ptr<FAppsFlyerStubTransport> Stub = AppsFlyerTests::Restart(AppsFlyerRpc::Platform::Android);
	if (!TestNotNull(TEXT("stub transport"), Stub.get()))
	{
		return false;
	}

	Stub->SetResponse(TEXT("getAppsFlyerUID"), TEXT("{\"success\":true,\"data\":\"uid-9\"}"));
	const FAppsFlyerStringTask Task = FAppsFlyerApi::GetAppsFlyerUID();
	TestTrue(TEXT("task finishes"), AppsFlyerTests::PumpUntil([&] { return Task.IsDone(); }));

	bool bRan = false;
	bool bOnGameThread = false;
	FString Value;
	Task.Then([&](const FAppsFlyerStringResult& Result) {
		bRan = true;
		bOnGameThread = IsInGameThread();
		Value = Result.Value;
	});
	TestFalse(TEXT("not run inside Then()"), bRan);
	TestTrue(TEXT("runs on a later game-thread tick"), AppsFlyerTests::PumpUntil([&] { return bRan; }));
	TestTrue(TEXT("on the game thread"), bOnGameThread);
	TestEqual(TEXT("with the finished result"), Value, FString(TEXT("uid-9")));

	AppsFlyerTests::RestoreDefault();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAppsFlyerCallbacksLiveComponentTest, "AppsFlyer.Callbacks.ConversionToLiveComponent", AppsFlyerTests::Flags)
bool FAppsFlyerCallbacksLiveComponentTest::RunTest(const FString&)
{
	const std::shared_ptr<FAppsFlyerStubTransport> Stub = AppsFlyerTests::Restart(AppsFlyerRpc::Platform::Android);
	if (!TestNotNull(TEXT("stub transport"), Stub.get()))
	{
		return false;
	}
	AfRegisterRouterListeners(*Stub);

	FAfTestGameWorld GameWorld;
	TStrongObjectPtr<UAppsFlyerTestEventSink> Sink(NewObject<UAppsFlyerTestEventSink>());
	UAppsFlyerSDKCallbacks* Component = GameWorld.SpawnCallbacks(Sink.Get());
	TestTrue(TEXT("component has begun play"), Component->HasBegunPlay());

	Stub->EmitEvent(TEXT("{\"event\":\"onConversionDataSuccess\",\"data\":{\"af_status\":\"Non-organic\",\"is_first_launch\":true}}"));
	Stub->EmitEvent(TEXT("{\"event\":\"onConversionDataFail\",\"data\":{\"error\":\"timeout\"}}"));
	TestTrue(TEXT("both delivered"),
	         AppsFlyerTests::PumpUntil([&] { return Sink->Conversions.Num() == 1 && Sink->Failures.Num() == 1; }));
	TestEqual(TEXT("nothing held"), AppsFlyerCallbacksRouter::NumPending(), 0);
	TestTrue(TEXT("broadcast on the game thread"), Sink->bAllOnGameThread);
	if (Sink->Conversions.Num() == 1)
	{
		const TMap<FString, FString>& Data = Sink->Conversions[0].InstallData;
		TestEqual(TEXT("string member"), Data.FindRef(TEXT("af_status")), FString(TEXT("Non-organic")));
		TestEqual(TEXT("bool member as JSON text"), Data.FindRef(TEXT("is_first_launch")), FString(TEXT("true")));
	}
	if (Sink->Failures.Num() == 1)
	{
		TestEqual(TEXT("failure message"), Sink->Failures[0], FString(TEXT("timeout")));
	}

	AppsFlyerTests::RestoreDefault();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAppsFlyerCallbacksHeldThenDeliveredTest, "AppsFlyer.Callbacks.HeldEventsGoToFirstComponent", AppsFlyerTests::Flags)
bool FAppsFlyerCallbacksHeldThenDeliveredTest::RunTest(const FString&)
{
	const std::shared_ptr<FAppsFlyerStubTransport> Stub = AppsFlyerTests::Restart(AppsFlyerRpc::Platform::Ios);
	if (!TestNotNull(TEXT("stub transport"), Stub.get()))
	{
		return false;
	}
	AfRegisterRouterListeners(*Stub);

	// Cold start: conversion data arrives before any component is in play.
	Stub->EmitEvent(TEXT("{\"event\":\"onConversionDataSuccess\",\"data\":{\"af_status\":\"Organic\"}}"));
	AppsFlyerTests::PumpUntil([] { return AppsFlyerCallbacksRouter::NumPending() == 1; });
	TestEqual(TEXT("held"), AppsFlyerCallbacksRouter::NumPending(), 1);

	FAfTestGameWorld GameWorld;
	TStrongObjectPtr<UAppsFlyerTestEventSink> Sink(NewObject<UAppsFlyerTestEventSink>());
	GameWorld.SpawnCallbacks(Sink.Get());
	TestEqual(TEXT("not delivered inside BeginPlay"), Sink->Conversions.Num(), 0);
	GameWorld.Tick();
	TestEqual(TEXT("delivered on the next tick"), Sink->Conversions.Num(), 1);
	TestEqual(TEXT("and no longer held"), AppsFlyerCallbacksRouter::NumPending(), 0);

	// A second component does not get it again.
	TStrongObjectPtr<UAppsFlyerTestEventSink> Late(NewObject<UAppsFlyerTestEventSink>());
	GameWorld.SpawnCallbacks(Late.Get());
	GameWorld.Tick();
	TestEqual(TEXT("not delivered twice"), Late->Conversions.Num(), 0);

	AppsFlyerTests::RestoreDefault();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAppsFlyerCallbacksDeepLinkTest, "AppsFlyer.Callbacks.DeepLinkParsed", AppsFlyerTests::Flags)
bool FAppsFlyerCallbacksDeepLinkTest::RunTest(const FString&)
{
	struct FCase
	{
		AppsFlyerRpc::Platform Platform;
		const TCHAR* Name;
		const TCHAR* Event;
		EAppsFlyerDeepLinkStatus Status;
		const TCHAR* Value;  // expected deep_link_value, or empty
		const TCHAR* Error;
	};
	// Android and iOS send different event names, status spellings and deepLink shapes.
	const FCase Cases[] = {
		{AppsFlyerRpc::Platform::Android, TEXT("Android found"),
		 TEXT("{\"event\":\"onDeepLinking\",\"data\":{\"status\":\"FOUND\",\"deepLink\":{\"deep_link_value\":\"shoes\",\"is_deferred\":false}}}"),
		 EAppsFlyerDeepLinkStatus::Found, TEXT("shoes"), TEXT("")},
		{AppsFlyerRpc::Platform::Ios, TEXT("iOS found, deepLink as a JSON string"),
		 TEXT("{\"event\":\"onDeepLinkReceived\",\"data\":{\"status\":\"found\",\"deepLink\":\"{\\\"deep_link_value\\\":\\\"hats\\\"}\"}}"),
		 EAppsFlyerDeepLinkStatus::Found, TEXT("hats"), TEXT("")},
		{AppsFlyerRpc::Platform::Android, TEXT("Android not found"),
		 TEXT("{\"event\":\"onDeepLinking\",\"data\":{\"status\":\"NOT_FOUND\"}}"),
		 EAppsFlyerDeepLinkStatus::NotFound, TEXT(""), TEXT("")},
		{AppsFlyerRpc::Platform::Ios, TEXT("iOS error"),
		 TEXT("{\"event\":\"onDeepLinkReceived\",\"data\":{\"status\":\"failure\",\"error\":\"network\"}}"),
		 EAppsFlyerDeepLinkStatus::Error, TEXT(""), TEXT("network")},
	};

	for (const FCase& Case : Cases)
	{
		const std::shared_ptr<FAppsFlyerStubTransport> Stub = AppsFlyerTests::Restart(Case.Platform);
		if (!TestNotNull(TEXT("stub transport"), Stub.get()))
		{
			return false;
		}
		AfRegisterRouterListeners(*Stub);

		FAfTestGameWorld GameWorld;
		TStrongObjectPtr<UAppsFlyerTestEventSink> Sink(NewObject<UAppsFlyerTestEventSink>());
		GameWorld.SpawnCallbacks(Sink.Get());

		Stub->EmitEvent(Case.Event);
		const bool bDelivered = AppsFlyerTests::PumpUntil([&] { return Sink->DeepLinks.Num() == 1; });
		TestTrue(FString::Printf(TEXT("%s: delivered"), Case.Name), bDelivered);
		if (!bDelivered)
		{
			continue;
		}
		const FAppsFlyerDeepLinkResult& Result = Sink->DeepLinks[0];
		TestEqual(FString::Printf(TEXT("%s: status"), Case.Name), static_cast<int32>(Result.Status),
		          static_cast<int32>(Case.Status));
		TestEqual(FString::Printf(TEXT("%s: deep_link_value"), Case.Name), Result.DeepLink.FindRef(TEXT("deep_link_value")),
		          FString(Case.Value));
		TestEqual(FString::Printf(TEXT("%s: error"), Case.Name), Result.Error, FString(Case.Error));
		TestTrue(FString::Printf(TEXT("%s: on the game thread"), Case.Name), Sink->bAllOnGameThread);
	}

	AppsFlyerTests::RestoreDefault();
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
