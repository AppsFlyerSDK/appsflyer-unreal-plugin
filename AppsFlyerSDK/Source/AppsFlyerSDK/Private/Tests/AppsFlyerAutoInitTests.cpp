// T2-UAT-04 to 07: the Settings-driven start against the stub transport.
// Run: Session Frontend -> Automation -> AppsFlyer, or -ExecCmds="Automation RunTests AppsFlyer".

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Async/TaskGraphInterfaces.h"
#include "Dom/JsonObject.h"
#include "HAL/PlatformProcess.h"
#include "HAL/PlatformTime.h"
#include "Misc/AutomationTest.h"
#include "RpcUnreal/AppsFlyerRpcAdapters.h"
#include "RpcUnreal/AppsFlyerRpcUnreal.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Settings/AppsFlyerAutoInit.h"
#include "Settings/AppsFlyerCallbacksRouter.h"

namespace
{
	constexpr EAutomationTestFlags AfTestFlags =
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

	// A fresh client, so setPluginInfo is sent again and no earlier request is recorded.
	std::shared_ptr<FAppsFlyerStubTransport> AfRestart(AppsFlyerRpc::Platform Platform)
	{
		AppsFlyerRpcUnreal::Shutdown();
		AppsFlyerRpcUnreal::Startup();
		AppsFlyerCallbacksRouter::Reset();
		std::shared_ptr<FAppsFlyerStubTransport> Stub = AppsFlyerRpcUnreal::GetStubTransport();
		if (Stub)
		{
			Stub->SetPlatform(Platform);
		}
		return Stub;
	}

	// Leaves the editor with the default client, as after module startup.
	void AfRestoreDefault()
	{
		AppsFlyerRpcUnreal::Shutdown();
		AppsFlyerRpcUnreal::Startup();
		AppsFlyerCallbacksRouter::Reset();
	}

	FString AfWireMethod(const FString& RequestJson)
	{
		TSharedPtr<FJsonObject> Object;
		const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(RequestJson);
		if (FJsonSerializer::Deserialize(Reader, Object) && Object.IsValid())
		{
			return Object->GetStringField(TEXT("method"));
		}
		return FString();
	}

	TArray<FString> AfWireMethods(const FAppsFlyerStubTransport& Stub)
	{
		TArray<FString> Methods;
		for (const FString& Request : Stub.GetRequests())
		{
			Methods.Add(AfWireMethod(Request));
		}
		return Methods;
	}

	// Runs game-thread work (completions, events) until Done() or the timeout.
	bool AfPumpUntil(TFunctionRef<bool()> Done, double TimeoutSeconds = 5.0)
	{
		const double End = FPlatformTime::Seconds() + TimeoutSeconds;
		while (FPlatformTime::Seconds() < End)
		{
			FTaskGraphInterface::Get().ProcessThreadUntilIdle(ENamedThreads::GameThread);
			if (Done())
			{
				return true;
			}
			FPlatformProcess::Sleep(0.005f);
		}
		FTaskGraphInterface::Get().ProcessThreadUntilIdle(ENamedThreads::GameThread);
		return Done();
	}

	FAppsFlyerAutoInitConfig AfFullConfig(bool bAutoStart)
	{
		FAppsFlyerAutoInitConfig Config;
		Config.DevKey = TEXT("test-dev-key");
		Config.AppleAppId = TEXT("123456789");
		Config.CurrencyCode = TEXT("USD");
		Config.bDebug = true;
		Config.bAutoStart = bAutoStart;
		Config.bEnableTCFDataCollection = true;
		Config.bDisableSKAdNetwork = true;
		Config.bDisableAppSetId = true;
		return Config;
	}

	const TArray<FString> AfExpectedIOSChain = {
		TEXT("registerDeeplinkListener"), TEXT("registerConversionListener"), TEXT("isDebug"),
		TEXT("setCurrencyCode"), TEXT("enableTCFDataCollection"), TEXT("setDisableSKAdNetwork"),
		TEXT("setPluginInfo"), TEXT("initialize"), TEXT("registerSessionReadyListener")};

	const TArray<FString> AfExpectedAndroidChain = {
		TEXT("subscribeForDeepLink"), TEXT("registerConversionListener"), TEXT("isDebug"),
		TEXT("setCurrencyCode"), TEXT("enableTCFDataCollection"), TEXT("disableAppSetId"),
		TEXT("setPluginInfo"), TEXT("init"), TEXT("registerSessionReadyListener")};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAppsFlyerAutoInitIOSOrderTest, "AppsFlyer.AutoInit.WireOrderIOS", AfTestFlags)
bool FAppsFlyerAutoInitIOSOrderTest::RunTest(const FString&)
{
	const std::shared_ptr<FAppsFlyerStubTransport> Stub = AfRestart(AppsFlyerRpc::Platform::Ios);
	if (!TestNotNull(TEXT("stub transport"), Stub.get()))
	{
		return false;
	}
	TestTrue(TEXT("Run returns true with a dev key"), AppsFlyerAutoInit::Run(AfFullConfig(true), AppsFlyerRpc::Platform::Ios));
	AfPumpUntil([&] { return Stub->GetRequests().Num() >= AfExpectedIOSChain.Num(); });
	TestEqual(TEXT("iOS wire order before session ready"), AfWireMethods(*Stub), AfExpectedIOSChain);

	// start runs from the session-ready callback.
	Stub->EmitEvent(TEXT("{\"event\":\"onSessionReady\",\"data\":{}}"));
	AfPumpUntil([&] { return AfWireMethods(*Stub).Contains(TEXT("start")); });
	TestEqual(TEXT("start is sent last"), AfWireMethods(*Stub).Last(), FString(TEXT("start")));

	AfRestoreDefault();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAppsFlyerAutoInitAndroidOrderTest, "AppsFlyer.AutoInit.WireOrderAndroid", AfTestFlags)
bool FAppsFlyerAutoInitAndroidOrderTest::RunTest(const FString&)
{
	const std::shared_ptr<FAppsFlyerStubTransport> Stub = AfRestart(AppsFlyerRpc::Platform::Android);
	if (!TestNotNull(TEXT("stub transport"), Stub.get()))
	{
		return false;
	}
	AppsFlyerAutoInit::Run(AfFullConfig(true), AppsFlyerRpc::Platform::Android);
	AfPumpUntil([&] { return Stub->GetRequests().Num() >= AfExpectedAndroidChain.Num(); });
	TestEqual(TEXT("Android wire order: no SKAdNetwork call, disableAppSetId instead"), AfWireMethods(*Stub),
	          AfExpectedAndroidChain);

	// No appId on Android.
	for (const FString& Request : Stub->GetRequests())
	{
		if (AfWireMethod(Request) == TEXT("init"))
		{
			TestFalse(TEXT("Android init has no appId"), Request.Contains(TEXT("appId")));
		}
	}

	AfRestoreDefault();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAppsFlyerAutoInitNoAutoStartTest, "AppsFlyer.AutoInit.NoAutoStart", AfTestFlags)
bool FAppsFlyerAutoInitNoAutoStartTest::RunTest(const FString&)
{
	const std::shared_ptr<FAppsFlyerStubTransport> Stub = AfRestart(AppsFlyerRpc::Platform::Ios);
	if (!TestNotNull(TEXT("stub transport"), Stub.get()))
	{
		return false;
	}
	AppsFlyerAutoInit::Run(AfFullConfig(false), AppsFlyerRpc::Platform::Ios);
	AfPumpUntil([&] { return Stub->GetRequests().Num() >= AfExpectedIOSChain.Num(); });
	TestEqual(TEXT("same chain without start"), AfWireMethods(*Stub), AfExpectedIOSChain);

	Stub->EmitEvent(TEXT("{\"event\":\"onSessionReady\",\"data\":{}}"));
	AfPumpUntil([] { return false; }, 0.3);
	TestFalse(TEXT("no start without bEnableAutoStart"), AfWireMethods(*Stub).Contains(TEXT("start")));

	AfRestoreDefault();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAppsFlyerAutoInitNoDevKeyTest, "AppsFlyer.AutoInit.NoDevKey", AfTestFlags)
bool FAppsFlyerAutoInitNoDevKeyTest::RunTest(const FString&)
{
	const std::shared_ptr<FAppsFlyerStubTransport> Stub = AfRestart(AppsFlyerRpc::Platform::Ios);
	if (!TestNotNull(TEXT("stub transport"), Stub.get()))
	{
		return false;
	}
	FAppsFlyerAutoInitConfig Config = AfFullConfig(true);
	Config.DevKey.Reset();
	TestFalse(TEXT("Run returns false without a dev key"), AppsFlyerAutoInit::Run(Config, AppsFlyerRpc::Platform::Ios));
	AfPumpUntil([] { return false; }, 0.2);
	TestEqual(TEXT("no calls"), Stub->GetRequests().Num(), 0);

	AfRestoreDefault();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAppsFlyerAutoInitHeldEventsTest, "AppsFlyer.AutoInit.EventsHeldWithoutComponent", AfTestFlags)
bool FAppsFlyerAutoInitHeldEventsTest::RunTest(const FString&)
{
	const std::shared_ptr<FAppsFlyerStubTransport> Stub = AfRestart(AppsFlyerRpc::Platform::Ios);
	if (!TestNotNull(TEXT("stub transport"), Stub.get()))
	{
		return false;
	}
	AppsFlyerAutoInit::Run(AfFullConfig(false), AppsFlyerRpc::Platform::Ios);
	AfPumpUntil([&] { return Stub->GetRequests().Num() >= AfExpectedIOSChain.Num(); });

	// No game world in this test, so no component is in play: the events are held.
	Stub->EmitEvent(TEXT("{\"event\":\"onConversionDataSuccess\",\"data\":{\"is_first_launch\":true}}"));
	Stub->EmitEvent(TEXT("{\"event\":\"onDeepLinkReceived\",\"data\":{\"status\":\"FOUND\",\"deepLink\":{\"deep_link_value\":\"x\"}}}"));
	AfPumpUntil([] { return AppsFlyerCallbacksRouter::NumPending() >= 2; });
	TestEqual(TEXT("conversion and deep link held"), AppsFlyerCallbacksRouter::NumPending(), 2);

	AfRestoreDefault();
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
