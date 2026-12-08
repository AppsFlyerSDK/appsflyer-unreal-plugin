// AppsFlyer SDK 7: result, callback and task types used by the generated API
// (Generated/AppsFlyerApi.h and Generated/AppsFlyerSDKLibrary.h).

#pragma once

#include "CoreMinimal.h"
#include "Async/Async.h"
#include "Dom/JsonObject.h"
#include "HAL/CriticalSection.h"
#include "Misc/ScopeLock.h"
#include "Templates/Function.h"
#include "Templates/SharedPointer.h"

#include "AppsFlyerRpcTypes.generated.h"

/** Outcome of one SDK 7 call. */
USTRUCT(BlueprintType)
struct APPSFLYERSDK_API FAppsFlyerResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "AppsFlyer|SDK 7")
	bool bSuccess = false;

	/** `data` from the native response as compact JSON ("null" when there is none). */
	UPROPERTY(BlueprintReadOnly, Category = "AppsFlyer|SDK 7")
	FString DataJson = TEXT("null");

	/** Empty on success. Native error codes are passed through; plugin codes are listed in RpcTypes.h. */
	UPROPERTY(BlueprintReadOnly, Category = "AppsFlyer|SDK 7")
	FString ErrorCode;

	UPROPERTY(BlueprintReadOnly, Category = "AppsFlyer|SDK 7")
	FString ErrorMessage;
};

/** Result of a call that returns a string, e.g. getAppsFlyerUID. */
USTRUCT(BlueprintType)
struct APPSFLYERSDK_API FAppsFlyerStringResult : public FAppsFlyerResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "AppsFlyer|SDK 7")
	FString Value;

	/** False when the call failed or the native side returned null. */
	UPROPERTY(BlueprintReadOnly, Category = "AppsFlyer|SDK 7")
	bool bHasValue = false;
};

/** Result of a call that returns a bool, e.g. isStopped. */
USTRUCT(BlueprintType)
struct APPSFLYERSDK_API FAppsFlyerBoolResult : public FAppsFlyerResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "AppsFlyer|SDK 7")
	bool Value = false;
};

/** Payload of a listener callback (conversion data, deep link, session ready). */
USTRUCT(BlueprintType)
struct APPSFLYERSDK_API FAppsFlyerCallbackPayload
{
	GENERATED_BODY()

	/** The whole payload as compact JSON. */
	UPROPERTY(BlueprintReadOnly, Category = "AppsFlyer|SDK 7")
	FString DataJson = TEXT("null");

	/** Top-level members of an object payload. Strings as-is; other values as JSON text. */
	UPROPERTY(BlueprintReadOnly, Category = "AppsFlyer|SDK 7")
	TMap<FString, FString> Data;

	/** The payload parsed as an object, or null when it is not an object. C++ only. */
	TSharedPtr<FJsonObject> Object;
};

UENUM(BlueprintType)
enum class EAppsFlyerDeepLinkStatus : uint8
{
	Found,
	NotFound,
	Error,
};

/** onDeepLinking payload with the Android and iOS differences removed. */
USTRUCT(BlueprintType)
struct APPSFLYERSDK_API FAppsFlyerDeepLinkResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "AppsFlyer|SDK 7")
	EAppsFlyerDeepLinkStatus Status = EAppsFlyerDeepLinkStatus::NotFound;

	UPROPERTY(BlueprintReadOnly, Category = "AppsFlyer|SDK 7")
	FString Error;

	/** The deep link object as compact JSON ("{}" when absent). */
	UPROPERTY(BlueprintReadOnly, Category = "AppsFlyer|SDK 7")
	FString DeepLinkJson = TEXT("{}");

	/** Top-level members of the deep link object. Strings as-is; other values as JSON text. */
	UPROPERTY(BlueprintReadOnly, Category = "AppsFlyer|SDK 7")
	TMap<FString, FString> DeepLink;
};

DECLARE_DYNAMIC_DELEGATE_OneParam(FAppsFlyerResultDelegate, const FAppsFlyerResult&, Result);
DECLARE_DYNAMIC_DELEGATE_OneParam(FAppsFlyerStringResultDelegate, const FAppsFlyerStringResult&, Result);
DECLARE_DYNAMIC_DELEGATE_OneParam(FAppsFlyerBoolResultDelegate, const FAppsFlyerBoolResult&, Result);
DECLARE_DYNAMIC_DELEGATE_OneParam(FAppsFlyerCallbackDelegate, const FAppsFlyerCallbackPayload&, Payload);

/** Shared state of a TAppsFlyerTask. The result is set once, on the game thread. */
template <typename ResultT>
class TAppsFlyerTaskState
{
public:
	void AddCompletion(TFunction<void(const ResultT&)> Completion)
	{
		if (!Completion)
		{
			return;
		}
		ResultT Snapshot;
		{
			FScopeLock Lock(&Mutex);
			if (!bDone)
			{
				Pending.Add(MoveTemp(Completion));
				return;
			}
			Snapshot = Result;
		}
		// Already finished: still deliver on a later game-thread tick, never inside Then(),
		// so the caller sees the same order whether or not the call has completed.
		AsyncTask(ENamedThreads::GameThread,
			[Completion = MoveTemp(Completion), Snapshot = MoveTemp(Snapshot)]() { Completion(Snapshot); });
	}

	/** Returns false if a result was already set. */
	bool Finish(const ResultT& InResult)
	{
		TArray<TFunction<void(const ResultT&)>> ToRun;
		{
			FScopeLock Lock(&Mutex);
			if (bDone)
			{
				return false;
			}
			bDone = true;
			Result = InResult;
			ToRun = MoveTemp(Pending);
		}
		for (TFunction<void(const ResultT&)>& Completion : ToRun)
		{
			Completion(Result);
		}
		return true;
	}

	bool IsDone() const
	{
		FScopeLock Lock(&Mutex);
		return bDone;
	}

	/** Valid only when IsDone() is true. */
	ResultT GetResult() const
	{
		FScopeLock Lock(&Mutex);
		return Result;
	}

private:
	mutable FCriticalSection Mutex;
	bool bDone = false;
	ResultT Result;
	TArray<TFunction<void(const ResultT&)>> Pending;
};

/**
 * Handle to a running SDK 7 call. Copies share the same state.
 * Then() callbacks always run on the game thread, also when the call has already finished.
 */
template <typename ResultT>
class TAppsFlyerTask
{
public:
	using FState = TAppsFlyerTaskState<ResultT>;

	TAppsFlyerTask() = default;
	explicit TAppsFlyerTask(TSharedRef<FState, ESPMode::ThreadSafe> InState) : State(MoveTemp(InState)) {}

	const TAppsFlyerTask& Then(TFunction<void(const ResultT&)> Completion) const
	{
		if (State.IsValid())
		{
			State->AddCompletion(MoveTemp(Completion));
		}
		return *this;
	}

	bool IsValid() const { return State.IsValid(); }
	bool IsDone() const { return State.IsValid() && State->IsDone(); }

	/** Valid only when IsDone() is true. */
	ResultT GetResult() const { return State.IsValid() ? State->GetResult() : ResultT(); }

private:
	TSharedPtr<FState, ESPMode::ThreadSafe> State;
};

using FAppsFlyerTask = TAppsFlyerTask<FAppsFlyerResult>;
using FAppsFlyerStringTask = TAppsFlyerTask<FAppsFlyerStringResult>;
using FAppsFlyerBoolTask = TAppsFlyerTask<FAppsFlyerBoolResult>;
