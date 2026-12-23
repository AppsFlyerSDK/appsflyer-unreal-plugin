#include "AppsFlyerAsyncActions.h"

#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Generated/AppsFlyerApi.h"

void UAppsFlyerAsyncActionBase::KeepAlive(const UObject* WorldContextObject)
{
	UWorld* World = GEngine != nullptr && WorldContextObject != nullptr
		? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull)
		: nullptr;
	if (World != nullptr && World->GetGameInstance() != nullptr)
	{
		RegisterWithGameInstance(World->GetGameInstance());
	}
	else
	{
		// No game instance (editor utility, or a world without one): the root set keeps the node
		// until the call completes. Every call completes, except when the engine shuts down first;
		// then the node stays rooted until exit.
		AddToRoot();
		bRooted = true;
	}
}

bool UAppsFlyerAsyncActionBase::BeginFinish()
{
	if (bFinished)
	{
		return false;
	}
	bFinished = true;
	if (bRooted)
	{
		RemoveFromRoot();
		bRooted = false;
	}
	SetReadyToDestroy();
	return true;
}

// init

UAppsFlyerInitAsyncAction* UAppsFlyerInitAsyncAction::InitAsync(UObject* WorldContextObject, const FAppsFlyerInitParams& Params)
{
	UAppsFlyerInitAsyncAction* Action = NewObject<UAppsFlyerInitAsyncAction>();
	Action->Params = Params;
	Action->KeepAlive(WorldContextObject);
	return Action;
}

void UAppsFlyerInitAsyncAction::Activate()
{
	TWeakObjectPtr<UAppsFlyerInitAsyncAction> WeakThis(this);
	FAppsFlyerApi::Init(Params, [WeakThis](const FAppsFlyerResult& Result) {
		if (UAppsFlyerInitAsyncAction* Self = WeakThis.Get())
		{
			Self->Complete(Result);
		}
	});
}

void UAppsFlyerInitAsyncAction::Complete(const FAppsFlyerResult& Result)
{
	if (BeginFinish())
	{
		(Result.bSuccess ? OnSuccess : OnFailure).Broadcast(Result);
	}
}

// start

UAppsFlyerStartAsyncAction* UAppsFlyerStartAsyncAction::StartAsync(UObject* WorldContextObject, bool bAwaitResponse)
{
	UAppsFlyerStartAsyncAction* Action = NewObject<UAppsFlyerStartAsyncAction>();
	Action->bAwaitResponse = bAwaitResponse;
	Action->KeepAlive(WorldContextObject);
	return Action;
}

void UAppsFlyerStartAsyncAction::Activate()
{
	TWeakObjectPtr<UAppsFlyerStartAsyncAction> WeakThis(this);
	FAppsFlyerApi::Start(bAwaitResponse, [WeakThis](const FAppsFlyerResult& Result) {
		if (UAppsFlyerStartAsyncAction* Self = WeakThis.Get())
		{
			Self->Complete(Result);
		}
	});
}

void UAppsFlyerStartAsyncAction::Complete(const FAppsFlyerResult& Result)
{
	if (BeginFinish())
	{
		(Result.bSuccess ? OnSuccess : OnFailure).Broadcast(Result);
	}
}

// getAppsFlyerUID

UAppsFlyerGetAppsFlyerUIDAsyncAction* UAppsFlyerGetAppsFlyerUIDAsyncAction::GetAppsFlyerUIDAsync(UObject* WorldContextObject)
{
	UAppsFlyerGetAppsFlyerUIDAsyncAction* Action = NewObject<UAppsFlyerGetAppsFlyerUIDAsyncAction>();
	Action->KeepAlive(WorldContextObject);
	return Action;
}

void UAppsFlyerGetAppsFlyerUIDAsyncAction::Activate()
{
	TWeakObjectPtr<UAppsFlyerGetAppsFlyerUIDAsyncAction> WeakThis(this);
	FAppsFlyerApi::GetAppsFlyerUID([WeakThis](const FAppsFlyerStringResult& Result) {
		if (UAppsFlyerGetAppsFlyerUIDAsyncAction* Self = WeakThis.Get())
		{
			Self->Complete(Result);
		}
	});
}

void UAppsFlyerGetAppsFlyerUIDAsyncAction::Complete(const FAppsFlyerStringResult& Result)
{
	if (BeginFinish())
	{
		(Result.bSuccess ? OnSuccess : OnFailure).Broadcast(Result.bHasValue ? Result.Value : FString(), Result);
	}
}

// validateAndLogInAppPurchase

UAppsFlyerValidateAndLogInAppPurchaseAsyncAction* UAppsFlyerValidateAndLogInAppPurchaseAsyncAction::ValidateAndLogInAppPurchaseAsync(
	UObject* WorldContextObject, const FAppsFlyerValidateAndLogInAppPurchaseParams& Params)
{
	UAppsFlyerValidateAndLogInAppPurchaseAsyncAction* Action = NewObject<UAppsFlyerValidateAndLogInAppPurchaseAsyncAction>();
	Action->Params = Params;
	Action->KeepAlive(WorldContextObject);
	return Action;
}

void UAppsFlyerValidateAndLogInAppPurchaseAsyncAction::Activate()
{
	TWeakObjectPtr<UAppsFlyerValidateAndLogInAppPurchaseAsyncAction> WeakThis(this);
	FAppsFlyerApi::ValidateAndLogInAppPurchase(Params, [WeakThis](const FAppsFlyerResult& Result) {
		if (UAppsFlyerValidateAndLogInAppPurchaseAsyncAction* Self = WeakThis.Get())
		{
			Self->Complete(Result);
		}
	});
}

void UAppsFlyerValidateAndLogInAppPurchaseAsyncAction::Complete(const FAppsFlyerResult& Result)
{
	if (BeginFinish())
	{
		(Result.bSuccess ? OnSuccess : OnFailure).Broadcast(Result);
	}
}
