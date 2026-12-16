// T2-UAT-04 to 07: the Settings-driven start against the stub transport.
// Run: Session Frontend -> Automation -> AppsFlyer, or -ExecCmds="Automation RunTests AppsFlyer".

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Settings/AppsFlyerAutoInit.h"
#include "Tests/AppsFlyerTestUtils.h"

using namespace AppsFlyerTests;

namespace
{
	constexpr EAutomationTestFlags AfTestFlags = AppsFlyerTests::Flags;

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
	const std::shared_ptr<FAppsFlyerStubTransport> Stub = Restart(AppsFlyerRpc::Platform::Ios);
	if (!TestNotNull(TEXT("stub transport"), Stub.get()))
	{
		return false;
	}
	TestTrue(TEXT("Run returns true with a dev key"), AppsFlyerAutoInit::Run(AfFullConfig(true), AppsFlyerRpc::Platform::Ios));
	PumpUntil([&] { return Stub->GetRequests().Num() >= AfExpectedIOSChain.Num(); });
	TestEqual(TEXT("iOS wire order before session ready"), WireMethods(*Stub), AfExpectedIOSChain);

	// start runs from the session-ready callback.
	Stub->EmitEvent(TEXT("{\"event\":\"onSessionReady\",\"data\":{}}"));
	PumpUntil([&] { return WireMethods(*Stub).Contains(TEXT("start")); });
	TestEqual(TEXT("start is sent last"), WireMethods(*Stub).Last(), FString(TEXT("start")));

	RestoreDefault();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAppsFlyerAutoInitAndroidOrderTest, "AppsFlyer.AutoInit.WireOrderAndroid", AfTestFlags)
bool FAppsFlyerAutoInitAndroidOrderTest::RunTest(const FString&)
{
	const std::shared_ptr<FAppsFlyerStubTransport> Stub = Restart(AppsFlyerRpc::Platform::Android);
	if (!TestNotNull(TEXT("stub transport"), Stub.get()))
	{
		return false;
	}
	AppsFlyerAutoInit::Run(AfFullConfig(true), AppsFlyerRpc::Platform::Android);
	PumpUntil([&] { return Stub->GetRequests().Num() >= AfExpectedAndroidChain.Num(); });
	TestEqual(TEXT("Android wire order: no SKAdNetwork call, disableAppSetId instead"), WireMethods(*Stub),
	          AfExpectedAndroidChain);

	// No appId on Android.
	for (const FString& Request : Stub->GetRequests())
	{
		if (WireMethod(Request) == TEXT("init"))
		{
			TestFalse(TEXT("Android init has no appId"), Request.Contains(TEXT("appId")));
		}
	}

	RestoreDefault();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAppsFlyerAutoInitManualDdlTest, "AppsFlyer.AutoInit.DisableAutomaticDeferredDeepLink", AfTestFlags)
bool FAppsFlyerAutoInitManualDdlTest::RunTest(const FString&)
{
	for (const AppsFlyerRpc::Platform Platform : {AppsFlyerRpc::Platform::Ios, AppsFlyerRpc::Platform::Android})
	{
		const bool bIOS = Platform == AppsFlyerRpc::Platform::Ios;
		const TArray<FString>& Expected = bIOS ? AfExpectedIOSChain : AfExpectedAndroidChain;
		const FString Init = bIOS ? TEXT("initialize") : TEXT("init");
		const std::shared_ptr<FAppsFlyerStubTransport> Stub = Restart(Platform);
		if (!TestNotNull(TEXT("stub transport"), Stub.get()))
		{
			return false;
		}
		FAppsFlyerAutoInitConfig Config = AfFullConfig(false);
		Config.bDisableAutomaticDeferredDeepLink = true;
		AppsFlyerAutoInit::Run(Config, Platform);
		PumpUntil([&] { return Stub->GetRequests().Num() >= Expected.Num() + 1; });
		const TArray<FString> Methods = WireMethods(*Stub);
		const int32 Disable = Methods.IndexOfByKey(FString(TEXT("disableAutomaticDeferredDeepLink")));
		const int32 InitIndex = Methods.IndexOfByKey(Init);
		TestTrue(TEXT("disableAutomaticDeferredDeepLink is sent"), Disable != INDEX_NONE);
		TestTrue(TEXT("disableAutomaticDeferredDeepLink goes before init"), Disable != INDEX_NONE && Disable < InitIndex);
		TestEqual(TEXT("one call more than the default chain"), Methods.Num(), Expected.Num() + 1);
		RestoreDefault();
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAppsFlyerAutoInitNoAutoStartTest, "AppsFlyer.AutoInit.NoAutoStart", AfTestFlags)
bool FAppsFlyerAutoInitNoAutoStartTest::RunTest(const FString&)
{
	const std::shared_ptr<FAppsFlyerStubTransport> Stub = Restart(AppsFlyerRpc::Platform::Ios);
	if (!TestNotNull(TEXT("stub transport"), Stub.get()))
	{
		return false;
	}
	AppsFlyerAutoInit::Run(AfFullConfig(false), AppsFlyerRpc::Platform::Ios);
	PumpUntil([&] { return Stub->GetRequests().Num() >= AfExpectedIOSChain.Num(); });
	TestEqual(TEXT("same chain without start"), WireMethods(*Stub), AfExpectedIOSChain);

	Stub->EmitEvent(TEXT("{\"event\":\"onSessionReady\",\"data\":{}}"));
	PumpUntil([] { return false; }, 0.3);
	TestFalse(TEXT("no start without bEnableAutoStart"), WireMethods(*Stub).Contains(TEXT("start")));

	RestoreDefault();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAppsFlyerAutoInitNoDevKeyTest, "AppsFlyer.AutoInit.NoDevKey", AfTestFlags)
bool FAppsFlyerAutoInitNoDevKeyTest::RunTest(const FString&)
{
	const std::shared_ptr<FAppsFlyerStubTransport> Stub = Restart(AppsFlyerRpc::Platform::Ios);
	if (!TestNotNull(TEXT("stub transport"), Stub.get()))
	{
		return false;
	}
	FAppsFlyerAutoInitConfig Config = AfFullConfig(true);
	Config.DevKey.Reset();
	TestFalse(TEXT("Run returns false without a dev key"), AppsFlyerAutoInit::Run(Config, AppsFlyerRpc::Platform::Ios));
	PumpUntil([] { return false; }, 0.2);
	TestEqual(TEXT("no calls"), Stub->GetRequests().Num(), 0);

	RestoreDefault();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAppsFlyerAutoInitHeldEventsTest, "AppsFlyer.AutoInit.EventsHeldWithoutComponent", AfTestFlags)
bool FAppsFlyerAutoInitHeldEventsTest::RunTest(const FString&)
{
	const std::shared_ptr<FAppsFlyerStubTransport> Stub = Restart(AppsFlyerRpc::Platform::Ios);
	if (!TestNotNull(TEXT("stub transport"), Stub.get()))
	{
		return false;
	}
	AppsFlyerAutoInit::Run(AfFullConfig(false), AppsFlyerRpc::Platform::Ios);
	PumpUntil([&] { return Stub->GetRequests().Num() >= AfExpectedIOSChain.Num(); });

	// No game world in this test, so no component is in play: the events are held.
	Stub->EmitEvent(TEXT("{\"event\":\"onConversionDataSuccess\",\"data\":{\"is_first_launch\":true}}"));
	Stub->EmitEvent(TEXT("{\"event\":\"onDeepLinkReceived\",\"data\":{\"status\":\"FOUND\",\"deepLink\":{\"deep_link_value\":\"x\"}}}"));
	PumpUntil([] { return AppsFlyerCallbacksRouter::NumPending() >= 2; });
	TestEqual(TEXT("conversion and deep link held"), AppsFlyerCallbacksRouter::NumPending(), 2);

	RestoreDefault();
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
