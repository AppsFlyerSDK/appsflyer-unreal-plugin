// AppsFlyer SDK 7: latent Blueprint nodes for the calls whose result a Blueprint usually waits
// for. Each node has On Success and On Failure exec pins, which fire once, on the game thread.
// The plain nodes in UAppsFlyerSDKLibrary (with an On Complete delegate pin) stay available.

#pragma once

#include "CoreMinimal.h"
#include "AppsFlyerRpcTypes.h"
#include "Generated/AppsFlyerSchemaTypes.h"
#include "Kismet/BlueprintAsyncActionBase.h"

#include "AppsFlyerAsyncActions.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FAppsFlyerAsyncResultPin, const FAppsFlyerResult&, Result);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FAppsFlyerAsyncStringResultPin, const FString&, Value, const FAppsFlyerStringResult&, Result);

/**
 * Keeps a node alive until its call completes: through the game instance when there is one,
 * otherwise through the root set (editor utilities). Completes once, then lets the node go.
 */
UCLASS(Abstract)
class APPSFLYERSDK_API UAppsFlyerAsyncActionBase : public UBlueprintAsyncActionBase
{
	GENERATED_BODY()

public:
	/** True once On Success or On Failure has fired. */
	bool IsFinished() const { return bFinished; }

protected:
	void KeepAlive(const UObject* WorldContextObject);
	/** Returns false if the node already finished; call before broadcasting. */
	bool BeginFinish();

private:
	bool bRooted = false;
	bool bFinished = false;
};

/** Latent `init`: initializes the SDK and waits for the result. */
UCLASS(meta = (HideThen = true))
class APPSFLYERSDK_API UAppsFlyerInitAsyncAction : public UAppsFlyerAsyncActionBase
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "AppsFlyer|SDK 7|Async", meta = (BlueprintInternalUseOnly = "true", WorldContext = "WorldContextObject", DisplayName = "init (async)"))
	static UAppsFlyerInitAsyncAction* InitAsync(UObject* WorldContextObject, const FAppsFlyerInitParams& Params);

	UPROPERTY(BlueprintAssignable)
	FAppsFlyerAsyncResultPin OnSuccess;

	UPROPERTY(BlueprintAssignable)
	FAppsFlyerAsyncResultPin OnFailure;

	virtual void Activate() override;

private:
	void Complete(const FAppsFlyerResult& Result);

	FAppsFlyerInitParams Params;
};

/** Latent `start`: starts measuring and waits for the result. */
UCLASS(meta = (HideThen = true))
class APPSFLYERSDK_API UAppsFlyerStartAsyncAction : public UAppsFlyerAsyncActionBase
{
	GENERATED_BODY()

public:
	/** With bAwaitResponse, the node waits for the server to answer the launch request. */
	UFUNCTION(BlueprintCallable, Category = "AppsFlyer|SDK 7|Async", meta = (BlueprintInternalUseOnly = "true", WorldContext = "WorldContextObject", DisplayName = "start (async)"))
	static UAppsFlyerStartAsyncAction* StartAsync(UObject* WorldContextObject, bool bAwaitResponse = false);

	UPROPERTY(BlueprintAssignable)
	FAppsFlyerAsyncResultPin OnSuccess;

	UPROPERTY(BlueprintAssignable)
	FAppsFlyerAsyncResultPin OnFailure;

	virtual void Activate() override;

private:
	void Complete(const FAppsFlyerResult& Result);

	bool bAwaitResponse = false;
};

/** Latent `getAppsFlyerUID`: On Success carries the AppsFlyer ID. */
UCLASS(meta = (HideThen = true))
class APPSFLYERSDK_API UAppsFlyerGetAppsFlyerUIDAsyncAction : public UAppsFlyerAsyncActionBase
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "AppsFlyer|SDK 7|Async", meta = (BlueprintInternalUseOnly = "true", WorldContext = "WorldContextObject", DisplayName = "getAppsFlyerUID (async)"))
	static UAppsFlyerGetAppsFlyerUIDAsyncAction* GetAppsFlyerUIDAsync(UObject* WorldContextObject);

	/** Value is the AppsFlyer ID. It is empty if the SDK has none yet (Result.bHasValue is false). */
	UPROPERTY(BlueprintAssignable)
	FAppsFlyerAsyncStringResultPin OnSuccess;

	UPROPERTY(BlueprintAssignable)
	FAppsFlyerAsyncStringResultPin OnFailure;

	virtual void Activate() override;

private:
	void Complete(const FAppsFlyerStringResult& Result);
};

/** Latent `validateAndLogInAppPurchase`: On Success carries the validation response in Result.DataJson. */
UCLASS(meta = (HideThen = true))
class APPSFLYERSDK_API UAppsFlyerValidateAndLogInAppPurchaseAsyncAction : public UAppsFlyerAsyncActionBase
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "AppsFlyer|SDK 7|Async", meta = (BlueprintInternalUseOnly = "true", WorldContext = "WorldContextObject", DisplayName = "validateAndLogInAppPurchase (async)"))
	static UAppsFlyerValidateAndLogInAppPurchaseAsyncAction* ValidateAndLogInAppPurchaseAsync(UObject* WorldContextObject, const FAppsFlyerValidateAndLogInAppPurchaseParams& Params);

	UPROPERTY(BlueprintAssignable)
	FAppsFlyerAsyncResultPin OnSuccess;

	UPROPERTY(BlueprintAssignable)
	FAppsFlyerAsyncResultPin OnFailure;

	virtual void Activate() override;

private:
	void Complete(const FAppsFlyerResult& Result);

	FAppsFlyerValidateAndLogInAppPurchaseParams Params;
};
