// Compiled as Objective-C++ on iOS (UnrealBuildTool passes -x objective-c++ for .cpp), without ARC.

#include "AfQaAutoRun.h"

#include "AfQaConfig.h"
#include "AfQaLog.h"
#include "AppsFlyerRpcHelpers.h"
#include "Containers/Ticker.h"
#include "HAL/PlatformTime.h"
#include "Dom/JsonObject.h"
#include "Generated/AppsFlyerApi.h"
#include "Policies/CondensedJsonPrintPolicy.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

#if PLATFORM_IOS
#include "IOS/IOSAppDelegate.h"
#import <Foundation/Foundation.h>
#import <UIKit/UIKit.h>
#endif

namespace
{
	const TCHAR* const E2eUserId = TEXT("e2e_user_42");

	FAfQaCredentials GCreds;
	bool GStartRequested = false;
	int32 GSessionReadyCount = 0;

	// Launch mode "ddl_manual" (E2E phase_7): automatic deferred deep linking off before init,
	// then performDeferredDeepLinking after start.
	const TCHAR* const DdlManualMode = TEXT("ddl_manual");
	bool GDdlManual = false;
	int32 GDeepLinkCallbacks = 0;
	FString GLastDeepLinkStatus;

	FString ErrorText(const FAppsFlyerResult& Result)
	{
		return Result.ErrorMessage.IsEmpty() ? (Result.ErrorCode.IsEmpty() ? FString(TEXT("failed")) : Result.ErrorCode)
		                                     : Result.ErrorMessage;
	}

	void LogError(const TCHAR* Tag, const FAppsFlyerResult& Result)
	{
		AfQaLog::Line(Tag, FString::Printf(TEXT("error: %s"), *ErrorText(Result)));
	}

	FString ToJson(const TSharedRef<FJsonObject>& Object)
	{
		FString Out;
		TSharedRef<TJsonWriter<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>> Writer =
			TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Out);
		FJsonSerializer::Serialize(Object, Writer);
		return Out;
	}

	FAppsFlyerLogEventParams Event(const TCHAR* Name, const TMap<FString, FString>& Values, bool bAwaitResponse)
	{
		FAppsFlyerLogEventParams Params;
		Params.EventName = Name;
		Params.SetEventValues(Values);
		Params.bAwaitResponse = bAwaitResponse;
		return Params;
	}

	// ---- listeners -------------------------------------------------------------------------

	void OnConversionSuccess(const FAppsFlyerCallbackPayload& Payload)
	{
		FString Fields;
		for (const TPair<FString, FString>& Pair : Payload.Data)
		{
			Fields += FString::Printf(TEXT("%s%s=%s"), Fields.IsEmpty() ? TEXT("") : TEXT(", "), *Pair.Key, *Pair.Value);
		}
		if (const FString* FirstLaunch = Payload.Data.Find(TEXT("is_first_launch")))
		{
			Fields = FString::Printf(TEXT("is_first_launch=%s, %s"), **FirstLaunch, *Fields);
		}
		AfQaLog::Callback(TEXT("onInstallConversionData"), FString::Printf(TEXT("received: {%s}"), *Fields));
	}

	void OnConversionFail(const FAppsFlyerCallbackPayload& Payload)
	{
		AfQaLog::Callback(TEXT("onInstallConversionData"), FString::Printf(TEXT("error: %s"), *Payload.DataJson));
	}

	void OnDeepLink(const FAppsFlyerCallbackPayload& Payload)
	{
		const FAppsFlyerDeepLinkResult Result = UAppsFlyerRpcHelpers::ParseDeepLinkResult(Payload);
		const TCHAR* Status = Result.Status == EAppsFlyerDeepLinkStatus::Found ? TEXT("FOUND")
			: Result.Status == EAppsFlyerDeepLinkStatus::Error ? TEXT("ERROR") : TEXT("NOT_FOUND");
		const FString* Value = Result.DeepLink.Find(TEXT("deep_link_value"));
		++GDeepLinkCallbacks;
		GLastDeepLinkStatus = Status;
		AfQaLog::Callback(TEXT("onDeepLinking"), FString::Printf(TEXT("received: status=%s, deep_link_value=%s%s"), Status,
			Value ? **Value : TEXT(""), Result.Error.IsEmpty() ? TEXT("") : *FString::Printf(TEXT(", error=%s"), *Result.Error)));
	}

	// ---- post-start chain ------------------------------------------------------------------

	void ScheduleComplete()
	{
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([](float) {
			AfQaLog::Line(TEXT("AUTO_APIS"), TEXT("--- Auto run complete ---"));
			return false;
		}), 1.5f);
	}

	// ---- manual deferred deep linking (launch mode ddl_manual) ------------------------------

	// Ticks every 0.5 s until Done returns true or Seconds pass, then calls Then(bTimedOut).
	void WaitFor(float Seconds, TFunction<bool()> Done, TFunction<void(bool)> Then)
	{
		const double Deadline = FPlatformTime::Seconds() + Seconds;
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Deadline, Done, Then](float) {
			const bool bDone = Done();
			if (bDone || FPlatformTime::Seconds() >= Deadline)
			{
				Then(!bDone);
				return false;
			}
			return true;
		}), 0.5f);
	}

	void RunManualDeferredDeepLink()
	{
		// Give an automatic lookup time to show up: with the automatic lookup on, the callback
		// arrives within a few seconds of start.
		WaitFor(8.f, []() { return false; }, [](bool) {
			const int32 Before = GDeepLinkCallbacks;
			AfQaLog::Line(TEXT("ddl"), FString::Printf(TEXT("callbacks before perform: %d"), Before));
			FAppsFlyerApi::PerformDeferredDeepLinking([Before](const FAppsFlyerResult& Result) {
				if (!Result.bSuccess)
				{
					LogError(TEXT("performDeferredDeepLinking"), Result);
					ScheduleComplete();
					return;
				}
				AfQaLog::Line(TEXT("performDeferredDeepLinking"), TEXT("result: SUCCESS"));
				WaitFor(30.f, [Before]() { return GDeepLinkCallbacks > Before; }, [](bool bTimedOut) {
					if (bTimedOut)
					{
						AfQaLog::Line(TEXT("ddl"), TEXT("no onDeepLinking after perform (timeout 30 s)"));
					}
					else
					{
						AfQaLog::Line(TEXT("ddl"), FString::Printf(TEXT("onDeepLinking after perform: status=%s"), *GLastDeepLinkStatus));
					}
					ScheduleComplete();
				});
			});
		});
	}

	// ---- P2-10: worker lane probe ----------------------------------------------------------
	// Every RPC runs on one serial worker. These steps time the slow calls (logEvent with
	// awaitResponse=true, validateAndLogInAppPurchase) and check whether a fast call queued right
	// behind one waits for it. Times run from the game-thread call to the game-thread completion.
	// The probe also records the longest frame while it runs (T2-QA-14).

	constexpr int32 LaneUidSamples = 5;
	constexpr float LaneTimeoutSec = 30.f;

	struct FLaneProbe
	{
		TArray<double> UidMs;
		double MaxFrameMs = 0.0;
		FTSTicker::FDelegateHandle FrameTicker;
	};
	FLaneProbe GLane;

	using FLaneDone = TFunction<void(bool bOk, const FString& Error)>;
	using FLaneCall = TFunction<void(FLaneDone Done)>;

	double NowMs()
	{
		return FPlatformTime::Seconds() * 1000.0;
	}

	void LaneLine(const FString& Message)
	{
		AfQaLog::Line(TEXT("lanes"), Message);
	}

	double UidMedianMs()
	{
		if (GLane.UidMs.Num() == 0)
		{
			return 0.0;
		}
		TArray<double> Sorted = GLane.UidMs;
		Sorted.Sort();
		return Sorted[Sorted.Num() / 2];
	}

	// Runs OnTimeout once after LaneTimeoutSec unless *bDone is set by then.
	void LaneTimeout(TSharedRef<bool> bDone, TFunction<void()> OnTimeout)
	{
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([bDone, OnTimeout](float) {
			if (!*bDone)
			{
				*bDone = true;
				OnTimeout();
			}
			return false;
		}), LaneTimeoutSec);
	}

	void LaneAwaitEvent(FLaneDone Done)
	{
		FAppsFlyerApi::LogEvent(Event(TEXT("qa_lane_await"), {{TEXT("note"), TEXT("p2_10")}}, true),
			[Done](const FAppsFlyerResult& Result) { Done(Result.bSuccess, Result.bSuccess ? FString() : ErrorText(Result)); });
	}

	void LaneValidatePurchase(FLaneDone Done)
	{
		// Made-up purchase: the server rejects it, which still times the round trip.
		FAppsFlyerValidateAndLogInAppPurchaseParams Params;
		Params.Purchase.PurchaseType = EAppsFlyerPurchaseType::OneTimePurchase;
		Params.Purchase.ProductId = TEXT("qa_lane_product");
		Params.Purchase.PurchaseToken = TEXT("qa_lane_invalid_token");
		Params.Purchase.TransactionId = TEXT("qa_lane_invalid_transaction");
		FAppsFlyerApi::ValidateAndLogInAppPurchase(Params,
			[Done](const FAppsFlyerResult& Result) { Done(Result.bSuccess, Result.bSuccess ? FString() : ErrorText(Result)); });
	}

	void LaneUidBaseline(int32 Remaining, TFunction<void()> Next)
	{
		if (Remaining == 0)
		{
			TArray<double> Sorted = GLane.UidMs;
			Sorted.Sort();
			LaneLine(FString::Printf(TEXT("uid_baseline samples=%d min_ms=%.1f median_ms=%.1f max_ms=%.1f"),
				Sorted.Num(), Sorted[0], UidMedianMs(), Sorted.Last()));
			Next();
			return;
		}
		const double T0 = NowMs();
		FAppsFlyerApi::GetAppsFlyerUID([Remaining, Next, T0](const FAppsFlyerStringResult&) {
			GLane.UidMs.Add(NowMs() - T0);
			LaneUidBaseline(Remaining - 1, Next);
		});
	}

	// The slow call on its own.
	void LaneAlone(const FString& Name, FLaneCall Call, TFunction<void()> Next)
	{
		const double T0 = NowMs();
		TSharedRef<bool> bDone = MakeShared<bool>(false);
		Call([Name, T0, Next, bDone](bool bOk, const FString& Error) {
			if (*bDone)
			{
				return;
			}
			*bDone = true;
			LaneLine(FString::Printf(TEXT("%s alone_ms=%.1f result=%s%s"), *Name, NowMs() - T0,
				bOk ? TEXT("ok") : TEXT("error"), Error.IsEmpty() ? TEXT("") : *(TEXT(" error=") + Error)));
			Next();
		});
		LaneTimeout(bDone, [Name, Next]() {
			LaneLine(FString::Printf(TEXT("%s alone timeout_s=%.0f"), *Name, LaneTimeoutSec));
			Next();
		});
	}

	// The slow call with getAppsFlyerUID sent right behind it. If the worker is the bottleneck,
	// the UID result arrives only after the slow call's.
	void LaneBehind(const FString& Name, FLaneCall Call, TFunction<void()> Next)
	{
		struct FState
		{
			double SlowMs = -1.0;
			double UidMs = -1.0;
		};
		const double T0 = NowMs();
		TSharedRef<FState> State = MakeShared<FState>();
		TSharedRef<bool> bDone = MakeShared<bool>(false);
		auto Finish = [Name, State, bDone, Next]() {
			if (*bDone || State->SlowMs < 0.0 || State->UidMs < 0.0)
			{
				return;
			}
			*bDone = true;
			const double Median = UidMedianMs();
			const bool bBlocked = State->UidMs >= State->SlowMs * 0.8 && State->UidMs > Median + 50.0;
			LaneLine(FString::Printf(TEXT("%s behind slow_ms=%.1f uid_behind_ms=%.1f uid_baseline_median_ms=%.1f blocked=%s"),
				*Name, State->SlowMs, State->UidMs, Median, bBlocked ? TEXT("yes") : TEXT("no")));
			Next();
		};
		Call([State, T0, Finish](bool, const FString&) {
			State->SlowMs = NowMs() - T0;
			Finish();
		});
		FAppsFlyerApi::GetAppsFlyerUID([State, T0, Finish](const FAppsFlyerStringResult&) {
			State->UidMs = NowMs() - T0;
			Finish();
		});
		LaneTimeout(bDone, [Name, State, Next]() {
			LaneLine(FString::Printf(TEXT("%s behind timeout_s=%.0f slow_ms=%.1f uid_behind_ms=%.1f"),
				*Name, LaneTimeoutSec, State->SlowMs, State->UidMs));
			Next();
		});
	}

	void RunLaneProbe(TFunction<void()> Next)
	{
		LaneLine(TEXT("--- Lane probe start ---"));
		GLane = FLaneProbe();
		GLane.FrameTicker = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([](float DeltaTime) {
			GLane.MaxFrameMs = FMath::Max(GLane.MaxFrameMs, DeltaTime * 1000.0);
			return true;
		}));

		auto Finish = [Next]() {
			FTSTicker::GetCoreTicker().RemoveTicker(GLane.FrameTicker);
			LaneLine(FString::Printf(TEXT("max_frame_ms=%.1f"), GLane.MaxFrameMs));
			LaneLine(TEXT("--- Lane probe complete ---"));
			Next();
		};
		LaneUidBaseline(LaneUidSamples, [Finish]() {
			LaneAlone(TEXT("logEvent_await"), &LaneAwaitEvent, [Finish]() {
				LaneBehind(TEXT("logEvent_await"), &LaneAwaitEvent, [Finish]() {
					LaneAlone(TEXT("validateAndLogInAppPurchase"), &LaneValidatePurchase, [Finish]() {
						LaneBehind(TEXT("validateAndLogInAppPurchase"), &LaneValidatePurchase, Finish);
					});
				});
			});
		});
	}

	void RunStopCycle()
	{
		FAppsFlyerApi::Stop(true, [](const FAppsFlyerResult& StopResult) {
			if (!StopResult.bSuccess)
			{
				LogError(TEXT("stop"), StopResult);
			}
			AfQaLog::Line(TEXT("stop"), TEXT("result: true"));

			FAppsFlyerApi::LogEvent(Event(TEXT("qa_suppressed"), {{TEXT("note"), TEXT("must_not_http_200_while_stopped")}}, false),
				[](const FAppsFlyerResult& Suppressed) {
					if (Suppressed.bSuccess)
					{
						AfQaLog::Line(TEXT("logEvent"), TEXT("name=qa_suppressed (unexpected success while stopped)"));
					}

					FAppsFlyerApi::Stop(false, [](const FAppsFlyerResult& ResumeResult) {
						if (!ResumeResult.bSuccess)
						{
							LogError(TEXT("stop"), ResumeResult);
						}
						AfQaLog::Line(TEXT("stop"), TEXT("result: false"));

						FAppsFlyerApi::LogEvent(Event(TEXT("qa_resumed"), {{TEXT("note"), TEXT("after_stop_false")}}, true),
							[](const FAppsFlyerResult& Resumed) {
								if (Resumed.bSuccess)
								{
									AfQaLog::Line(TEXT("logEvent"), TEXT("name=qa_resumed result: SUCCESS"));
								}
								else
								{
									LogError(TEXT("logEvent"), Resumed);
								}
								RunLaneProbe([]() { ScheduleComplete(); });
							});
					});
				});
		});
	}

	void RunAdRevenue()
	{
		FAppsFlyerLogAdRevenueParams Params;
		Params.MonetizationNetwork = TEXT("qa_network");
		Params.MediationNetwork = EAppsFlyerMediationNetwork::GoogleAdMob;
		Params.CurrencyIso4217Code = TEXT("USD");
		Params.Revenue = 0.42;
		Params.SetAdditionalParameters({{TEXT("ad_unit"), TEXT("qa_banner")}});
		FAppsFlyerApi::LogAdRevenue(Params, [](const FAppsFlyerResult& Result) {
			if (Result.bSuccess)
			{
				AfQaLog::Line(TEXT("logAdRevenue"), TEXT("result: SUCCESS network=qa_network revenue=0.42 USD"));
			}
			else
			{
				LogError(TEXT("logAdRevenue"), Result);
			}
			RunStopCycle();
		});
	}

	void RunIdentityEvent()
	{
		const TMap<FString, FString> Values = {
			{TEXT("customer_user_id"), E2eUserId},
			{TEXT("tenant"), TEXT("e2e_tenant")},
			{TEXT("check"), TEXT("identity_round_trip")},
		};
		FAppsFlyerApi::LogEvent(Event(TEXT("qa_identity_check"), Values, true), [](const FAppsFlyerResult& Result) {
			if (Result.bSuccess)
			{
				AfQaLog::Line(TEXT("logEvent"), TEXT("name=qa_identity_check payload={\"customer_user_id\":\"e2e_user_42\",\"tenant\":\"e2e_tenant\",\"check\":\"identity_round_trip\"}"));
				AfQaLog::Line(TEXT("event_payload"), TEXT("customer_user_id=e2e_user_42"));
			}
			else
			{
				AfQaLog::Line(TEXT("logEvent"), FString::Printf(TEXT("error: qa_identity_check %s"), *ErrorText(Result)));
			}
			RunAdRevenue();
		});
	}

	void RunCustomPurchase()
	{
		// Numbers and a nested map: only the C++ EventValuesJson keeps them (Blueprint EventValues are strings).
		TSharedRef<FJsonObject> Metadata = MakeShared<FJsonObject>();
		Metadata->SetStringField(TEXT("tier"), TEXT("gold"));
		Metadata->SetNumberField(TEXT("seats"), 2);
		TSharedRef<FJsonObject> Values = MakeShared<FJsonObject>();
		Values->SetStringField(TEXT("af_revenue"), TEXT("9.99"));
		Values->SetStringField(TEXT("af_currency"), TEXT("USD"));
		Values->SetObjectField(TEXT("metadata"), Metadata);

		FAppsFlyerLogEventParams Params;
		Params.EventName = TEXT("qa_custom_purchase");
		Params.EventValuesJson = Values;
		Params.bAwaitResponse = true;
		const FString Payload = ToJson(Values);
		FAppsFlyerApi::LogEvent(Params, [Payload](const FAppsFlyerResult& Result) {
			if (Result.bSuccess)
			{
				AfQaLog::Line(TEXT("logEvent"), FString::Printf(TEXT("name=qa_custom_purchase payload=%s"), *Payload));
			}
			else
			{
				AfQaLog::Line(TEXT("logEvent"), FString::Printf(TEXT("error: qa_custom_purchase %s"), *ErrorText(Result)));
			}
			RunIdentityEvent();
		});
	}

	void RunStandardEvents()
	{
		FAppsFlyerApi::LogEvent(Event(TEXT("qa_demo_launch"), {}, true), [](const FAppsFlyerResult& Launch) {
			if (Launch.bSuccess)
			{
				AfQaLog::Line(TEXT("logEvent(qa_demo_launch)"), TEXT("result: SUCCESS"));
			}
			else
			{
				AfQaLog::Line(TEXT("logEvent"), FString::Printf(TEXT("error: qa_demo_launch %s"), *ErrorText(Launch)));
			}

			const TMap<FString, FString> PurchaseValues = {
				{TEXT("af_revenue"), TEXT("12.34")},
				{TEXT("af_currency"), TEXT("USD")},
				{TEXT("af_content_id"), TEXT("qa_sku_1")},
			};
			FAppsFlyerApi::LogEvent(Event(TEXT("af_purchase"), PurchaseValues, true), [](const FAppsFlyerResult& Purchase) {
				if (Purchase.bSuccess)
				{
					AfQaLog::Line(TEXT("logEvent: af_purchase sent"), TEXT("result: SUCCESS"));
				}
				else
				{
					AfQaLog::Line(TEXT("logEvent"), FString::Printf(TEXT("error: af_purchase %s"), *ErrorText(Purchase)));
				}

				const TMap<FString, FString> ContentValues = {
					{TEXT("af_content_type"), TEXT("qa")},
					{TEXT("af_content_id"), TEXT("home")},
				};
				FAppsFlyerApi::LogEvent(Event(TEXT("af_content_view"), ContentValues, true), [](const FAppsFlyerResult& Content) {
					if (Content.bSuccess)
					{
						AfQaLog::Line(TEXT("logEvent: af_content_view sent"), TEXT("result: SUCCESS"));
					}
					else
					{
						AfQaLog::Line(TEXT("logEvent"), FString::Printf(TEXT("error: af_content_view %s"), *ErrorText(Content)));
					}
					RunCustomPurchase();
				});
			});
		});
	}

	void RunPostStartApis()
	{
		FAppsFlyerApi::GetSdkVersion([](const FAppsFlyerStringResult& Version) {
			if (Version.bSuccess)
			{
				AfQaLog::Line(TEXT("getSDKVersion"), FString::Printf(TEXT("result: %s"), Version.Value.IsEmpty() ? TEXT("OK") : *Version.Value));
			}
			else
			{
				LogError(TEXT("getSDKVersion"), Version);
			}

			FAppsFlyerApi::GetAppsFlyerUID([](const FAppsFlyerStringResult& Uid) {
				if (Uid.bSuccess)
				{
					AfQaLog::Line(TEXT("getAppsFlyerUID"), FString::Printf(TEXT("result: %s"), Uid.Value.IsEmpty() ? TEXT("OK") : *Uid.Value));
				}
				else
				{
					LogError(TEXT("getAppsFlyerUID"), Uid);
				}
				AfQaLog::Line(TEXT("AUTO_APIS"), TEXT("--- Post-start auto APIs complete ---"));
				if (GDdlManual)
				{
					RunManualDeferredDeepLink();
					return;
				}
				RunStandardEvents();
			});
		});
	}

	// ---- start -----------------------------------------------------------------------------

	void OnSessionReady()
	{
		++GSessionReadyCount;
		AfQaLog::Line(TEXT("sessionReady"), FString::Printf(TEXT("count=%d"), GSessionReadyCount));
		// Session ready fires again on every return to the foreground (deep-link phases). SDK 7
		// expects start on each one, so the Launch goes out and carries the deep link; the auto-run
		// itself runs once per process.
		if (GStartRequested)
		{
			FAppsFlyerApi::Start(false, [](const FAppsFlyerResult& Result) {
				if (!Result.bSuccess)
				{
					LogError(TEXT("start"), Result);
					return;
				}
				AfQaLog::Line(TEXT("start"), TEXT("session result: SUCCESS"));
			});
			return;
		}
		GStartRequested = true;

		FAppsFlyerApi::Start(true, [](const FAppsFlyerResult& Result) {
			if (!Result.bSuccess)
			{
				LogError(TEXT("start"), Result);
				return;
			}
			AfQaLog::Line(TEXT("start"), TEXT("result: SUCCESS"));
			RunPostStartApis();
		});
	}

	void AfterInit(const FAppsFlyerResult& Result)
	{
		if (!Result.bSuccess)
		{
			// Log it and go on: the checks still see every later step.
			LogError(TEXT("init"), Result);
		}
		FAppsFlyerApi::RegisterSessionReadyListener(
			[](const FAppsFlyerCallbackPayload&) { OnSessionReady(); },
			[](const FAppsFlyerResult& Registered) {
				if (!Registered.bSuccess)
				{
					LogError(TEXT("registerSessionReadyListener"), Registered);
					return;
				}
				// The session may have become ready before this listener was in place.
				FAppsFlyerApi::IsSessionReady([](const FAppsFlyerBoolResult& Ready) {
					if (Ready.bSuccess && Ready.Value)
					{
						OnSessionReady();
					}
				});
			});
	}

	void RunInit()
	{
		FAppsFlyerInitParams Params;
		Params.DevKey = GCreds.DevKey;
#if PLATFORM_IOS
		Params.SetAppId(GCreds.AppId);
#endif
		FAppsFlyerApi::Init(Params, &AfterInit);
	}

	void RunPreStartApis()
	{
		FAppsFlyerApi::EnableDebug(true, [](const FAppsFlyerResult& Debug) {
			if (!Debug.bSuccess)
			{
				LogError(TEXT("enableDebug"), Debug);
			}

			FAppsFlyerApi::SetCustomerUserId(E2eUserId, [](const FAppsFlyerResult& Cuid) {
				if (!Cuid.bSuccess)
				{
					LogError(TEXT("setCustomerUserId"), Cuid);
				}
				AfQaLog::Line(TEXT("setCustomerUserId"), FString::Printf(TEXT("result: %s"), E2eUserId));

				FAppsFlyerApi::SetCurrencyCode(TEXT("EUR"), [](const FAppsFlyerResult& Currency) {
					if (!Currency.bSuccess)
					{
						LogError(TEXT("setCurrencyCode"), Currency);
					}
					AfQaLog::Line(TEXT("setCurrencyCode"), TEXT("result: EUR"));

					FAppsFlyerSetAdditionalDataParams Additional;
					Additional.CustomData = {{TEXT("tenant"), TEXT("e2e_tenant")}, {TEXT("e2e_flag"), TEXT("1")}};
					FAppsFlyerApi::SetAdditionalData(Additional, [](const FAppsFlyerResult& AdditionalResult) {
						if (!AdditionalResult.bSuccess)
						{
							LogError(TEXT("setAdditionalData"), AdditionalResult);
						}
						AfQaLog::Line(TEXT("setAdditionalData"), TEXT("keys: tenant,e2e_flag payload={\"tenant\":\"e2e_tenant\",\"e2e_flag\":\"1\"}"));

						FAppsFlyerSetConsentDataParams Consent;
						Consent.bIsUserSubjectToGDPR = true;
						Consent.SetHasConsentForDataUsage(true).SetHasConsentForAdsPersonalization(true).SetHasConsentForAdStorage(true);
						FAppsFlyerApi::SetConsentData(Consent, [](const FAppsFlyerResult& ConsentResult) {
							if (ConsentResult.bSuccess)
							{
								AfQaLog::Line(TEXT("setConsentData"), TEXT("result: SUCCESS gdpr=true data_usage=true ads_personalization=true ad_storage=true"));
							}
							else
							{
								LogError(TEXT("setConsentData"), ConsentResult);
							}
							AfQaLog::Line(TEXT("AUTO_APIS"), TEXT("--- Pre-start auto APIs complete ---"));
							if (!GDdlManual)
							{
								RunInit();
								return;
							}
							FAppsFlyerApi::DisableAutomaticDeferredDeepLink([](const FAppsFlyerResult& Disabled) {
								if (Disabled.bSuccess)
								{
									AfQaLog::Line(TEXT("disableAutomaticDeferredDeepLink"), TEXT("result: SUCCESS"));
								}
								else
								{
									LogError(TEXT("disableAutomaticDeferredDeepLink"), Disabled);
								}
								RunInit();
							});
						});
					});
				});
			});
		});
	}

#if PLATFORM_IOS
	// "-deepLinkURL <url>" (simctl launch / devicectl process launch) lands in NSUserDefaults'
	// argument domain. Hand it to the SDK the way the app delegate hands over a real openURL.
	void ForwardLaunchDeepLink()
	{
		NSString* Url = [[NSUserDefaults standardUserDefaults] stringForKey:@"deepLinkURL"];
		if (Url.length == 0)
		{
			return;
		}
		AfQaLog::Line(TEXT("deepLinkURL"), FString::Printf(TEXT("launch argument: %s"), UTF8_TO_TCHAR(Url.UTF8String)));
		NSURL* Parsed = [NSURL URLWithString:Url];
		[Parsed retain];
		dispatch_async(dispatch_get_main_queue(), ^{
			FIOSCoreDelegates::OnOpenURL.Broadcast([UIApplication sharedApplication], Parsed, nil, nil);
			[Parsed release];
		});
	}
#endif
}

void AfQaAutoRun::Start()
{
	AfQaLog::Line(TEXT("AUTO_APIS"), TEXT("--- QA auto-run started ---"));
	if (!AfQaConfig::LoadCredentials(GCreds))
	{
		return;
	}
	const FString Mode = AfQaConfig::LaunchMode();
	if (!Mode.IsEmpty())
	{
		AfQaLog::Line(TEXT("AUTO_APIS"), FString::Printf(TEXT("launch mode: %s"), *Mode));
	}
	GDdlManual = Mode == DdlManualMode;

	FAppsFlyerApi::RegisterDeepLinkListener(&OnDeepLink, [](const FAppsFlyerResult& DeepLink) {
		if (!DeepLink.bSuccess)
		{
			LogError(TEXT("registerDeepLinkListener"), DeepLink);
			return;
		}
		FAppsFlyerApi::RegisterConversionListener(&OnConversionSuccess, &OnConversionFail, [](const FAppsFlyerResult& Conversion) {
			if (!Conversion.bSuccess)
			{
				LogError(TEXT("registerConversionListener"), Conversion);
				return;
			}
#if PLATFORM_IOS
			ForwardLaunchDeepLink();
#endif
			RunPreStartApis();
		});
	});
}
