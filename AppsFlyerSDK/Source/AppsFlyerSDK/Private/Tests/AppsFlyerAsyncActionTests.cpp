// P2-09: the latent Blueprint nodes (AppsFlyerAsyncActions.h) against the stub transport.
// Run: -ExecCmds="Automation RunTests AppsFlyer.Async".

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "AppsFlyerAsyncActions.h"
#include "Tests/AppsFlyerTestEventSink.h"
#include "Tests/AppsFlyerTestUtils.h"
#include "UObject/StrongObjectPtr.h"

namespace
{
	void BindResult(FAppsFlyerAsyncResultPin& Success, FAppsFlyerAsyncResultPin& Failure, UAppsFlyerTestEventSink* Sink)
	{
		Success.AddDynamic(Sink, &UAppsFlyerTestEventSink::OnAsyncSuccess);
		Failure.AddDynamic(Sink, &UAppsFlyerTestEventSink::OnAsyncFailure);
	}

	int32 NumResults(const UAppsFlyerTestEventSink* Sink)
	{
		return Sink->AsyncSuccesses.Num() + Sink->AsyncFailures.Num();
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAppsFlyerAsyncInitTest, "AppsFlyer.Async.InitSuccessThenFailure", AppsFlyerTests::Flags)
bool FAppsFlyerAsyncInitTest::RunTest(const FString&)
{
	const std::shared_ptr<FAppsFlyerStubTransport> Stub = AppsFlyerTests::Restart(AppsFlyerRpc::Platform::Ios);
	if (!TestNotNull(TEXT("stub transport"), Stub.get()))
	{
		return false;
	}
	TStrongObjectPtr<UAppsFlyerTestEventSink> Sink(NewObject<UAppsFlyerTestEventSink>());

	FAppsFlyerInitParams Params;
	Params.DevKey = TEXT("test-dev-key");
	Params.SetAppId(TEXT("123456789"));
	UAppsFlyerInitAsyncAction* Action = UAppsFlyerInitAsyncAction::InitAsync(nullptr, Params);
	BindResult(Action->OnSuccess, Action->OnFailure, Sink.Get());
	Action->Activate();
	TestTrue(TEXT("rooted without a game instance"), Action->IsRooted());
	TestEqual(TEXT("no pin fires inside Activate"), NumResults(Sink.Get()), 0);
	TestTrue(TEXT("completes"), AppsFlyerTests::PumpUntil([&] { return NumResults(Sink.Get()) > 0; }));
	TestEqual(TEXT("On Success fired once"), Sink->AsyncSuccesses.Num(), 1);
	TestEqual(TEXT("On Failure did not fire"), Sink->AsyncFailures.Num(), 0);
	TestTrue(TEXT("finished"), Action->IsFinished());
	TestFalse(TEXT("released from the root set"), Action->IsRooted());
	const TSharedPtr<FJsonObject> InitParams = AppsFlyerTests::LastParams(*Stub, TEXT("initialize"));  // iOS wire name of init
	if (TestTrue(TEXT("init request sent"), InitParams.IsValid()))
	{
		TestEqual(TEXT("devKey"), InitParams->GetStringField(TEXT("devKey")), FString(TEXT("test-dev-key")));
	}

	// A native error goes to On Failure, with the code and message.
	Stub->SetResponse(TEXT("initialize"), TEXT("{\"success\":false,\"error\":{\"code\":\"bad_key\",\"message\":\"Invalid dev key\"}}"));
	UAppsFlyerInitAsyncAction* Failing = UAppsFlyerInitAsyncAction::InitAsync(nullptr, Params);
	BindResult(Failing->OnSuccess, Failing->OnFailure, Sink.Get());
	Failing->Activate();
	TestTrue(TEXT("failure completes"), AppsFlyerTests::PumpUntil([&] { return Sink->AsyncFailures.Num() > 0; }));
	TestEqual(TEXT("still one success"), Sink->AsyncSuccesses.Num(), 1);
	if (Sink->AsyncFailures.Num() == 1)
	{
		TestEqual(TEXT("error code"), Sink->AsyncFailures[0].ErrorCode, FString(TEXT("bad_key")));
		TestEqual(TEXT("error message"), Sink->AsyncFailures[0].ErrorMessage, FString(TEXT("Invalid dev key")));
	}
	TestTrue(TEXT("pins fire on the game thread"), Sink->bAllOnGameThread);
	AppsFlyerTests::RestoreDefault();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAppsFlyerAsyncStartTest, "AppsFlyer.Async.StartPassesAwaitResponse", AppsFlyerTests::Flags)
bool FAppsFlyerAsyncStartTest::RunTest(const FString&)
{
	const std::shared_ptr<FAppsFlyerStubTransport> Stub = AppsFlyerTests::Restart(AppsFlyerRpc::Platform::Android);
	if (!TestNotNull(TEXT("stub transport"), Stub.get()))
	{
		return false;
	}
	TStrongObjectPtr<UAppsFlyerTestEventSink> Sink(NewObject<UAppsFlyerTestEventSink>());
	UAppsFlyerStartAsyncAction* Action = UAppsFlyerStartAsyncAction::StartAsync(nullptr, true);
	BindResult(Action->OnSuccess, Action->OnFailure, Sink.Get());
	Action->Activate();
	TestTrue(TEXT("completes"), AppsFlyerTests::PumpUntil([&] { return NumResults(Sink.Get()) > 0; }));
	TestEqual(TEXT("On Success"), Sink->AsyncSuccesses.Num(), 1);
	const TSharedPtr<FJsonObject> StartParams = AppsFlyerTests::LastParams(*Stub, TEXT("start"));
	if (TestTrue(TEXT("start request sent"), StartParams.IsValid()))
	{
		TestTrue(TEXT("awaitResponse"), StartParams->GetBoolField(TEXT("awaitResponse")));
	}
	AppsFlyerTests::RestoreDefault();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAppsFlyerAsyncUidTest, "AppsFlyer.Async.GetAppsFlyerUIDValue", AppsFlyerTests::Flags)
bool FAppsFlyerAsyncUidTest::RunTest(const FString&)
{
	const std::shared_ptr<FAppsFlyerStubTransport> Stub = AppsFlyerTests::Restart(AppsFlyerRpc::Platform::Android);
	if (!TestNotNull(TEXT("stub transport"), Stub.get()))
	{
		return false;
	}
	TStrongObjectPtr<UAppsFlyerTestEventSink> Sink(NewObject<UAppsFlyerTestEventSink>());
	auto Run = [&]() {
		UAppsFlyerGetAppsFlyerUIDAsyncAction* Action = UAppsFlyerGetAppsFlyerUIDAsyncAction::GetAppsFlyerUIDAsync(nullptr);
		Action->OnSuccess.AddDynamic(Sink.Get(), &UAppsFlyerTestEventSink::OnAsyncStringSuccess);
		Action->OnFailure.AddDynamic(Sink.Get(), &UAppsFlyerTestEventSink::OnAsyncStringFailure);
		const int32 Before = Sink->AsyncStringValues.Num();
		Action->Activate();
		return AppsFlyerTests::PumpUntil([&] { return Sink->AsyncStringValues.Num() > Before; });
	};

	Stub->SetResponse(TEXT("getAppsFlyerUID"), TEXT("{\"success\":true,\"data\":\"uid-42\"}"));
	TestTrue(TEXT("with a value: completes"), Run());
	// Null from the SDK: still On Success, with an empty Value and bHasValue false.
	Stub->SetResponse(TEXT("getAppsFlyerUID"), TEXT("{\"success\":true,\"data\":null}"));
	TestTrue(TEXT("null: completes"), Run());
	Stub->SetResponse(TEXT("getAppsFlyerUID"), TEXT("{\"success\":false,\"error\":{\"message\":\"boom\"}}"));
	TestTrue(TEXT("error: completes"), Run());

	if (TestEqual(TEXT("two successes"), Sink->AsyncStringSuccesses.Num(), 2) && Sink->AsyncStringValues.Num() == 3)
	{
		TestEqual(TEXT("Value pin"), Sink->AsyncStringValues[0], FString(TEXT("uid-42")));
		TestTrue(TEXT("bHasValue"), Sink->AsyncStringSuccesses[0].bHasValue);
		TestEqual(TEXT("null gives an empty Value"), Sink->AsyncStringValues[1], FString());
		TestFalse(TEXT("null gives bHasValue false"), Sink->AsyncStringSuccesses[1].bHasValue);
		TestEqual(TEXT("failure gives an empty Value"), Sink->AsyncStringValues[2], FString());
	}
	if (TestEqual(TEXT("one failure"), Sink->AsyncStringFailures.Num(), 1))
	{
		TestEqual(TEXT("failure message"), Sink->AsyncStringFailures[0].ErrorMessage, FString(TEXT("boom")));
	}
	AppsFlyerTests::RestoreDefault();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAppsFlyerAsyncValidateTest, "AppsFlyer.Async.ValidateAndLogInAppPurchase", AppsFlyerTests::Flags)
bool FAppsFlyerAsyncValidateTest::RunTest(const FString&)
{
	const std::shared_ptr<FAppsFlyerStubTransport> Stub = AppsFlyerTests::Restart(AppsFlyerRpc::Platform::Android);
	if (!TestNotNull(TEXT("stub transport"), Stub.get()))
	{
		return false;
	}
	TStrongObjectPtr<UAppsFlyerTestEventSink> Sink(NewObject<UAppsFlyerTestEventSink>());
	Stub->SetResponse(TEXT("validateAndLogInAppPurchase"), TEXT("{\"success\":true,\"data\":{\"status\":\"valid\"}}"));
	FAppsFlyerValidateAndLogInAppPurchaseParams Params;
	Params.Purchase.PurchaseType = EAppsFlyerPurchaseType::OneTimePurchase;
	Params.Purchase.ProductId = TEXT("sku-1");
	Params.Purchase.PurchaseToken = TEXT("token-1");
	UAppsFlyerValidateAndLogInAppPurchaseAsyncAction* Action =
		UAppsFlyerValidateAndLogInAppPurchaseAsyncAction::ValidateAndLogInAppPurchaseAsync(nullptr, Params);
	BindResult(Action->OnSuccess, Action->OnFailure, Sink.Get());
	Action->Activate();
	TestTrue(TEXT("completes"), AppsFlyerTests::PumpUntil([&] { return NumResults(Sink.Get()) > 0; }));
	if (TestEqual(TEXT("On Success"), Sink->AsyncSuccesses.Num(), 1))
	{
		const TSharedPtr<FJsonObject> Data = AppsFlyerTests::ParseObject(Sink->AsyncSuccesses[0].DataJson);
		TestTrue(TEXT("validation response in DataJson"), Data.IsValid() && Data->GetStringField(TEXT("status")) == TEXT("valid"));
	}
	TestTrue(TEXT("request sent"), AppsFlyerTests::LastParams(*Stub, TEXT("validateAndLogInAppPurchase")).IsValid());
	AppsFlyerTests::RestoreDefault();
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
