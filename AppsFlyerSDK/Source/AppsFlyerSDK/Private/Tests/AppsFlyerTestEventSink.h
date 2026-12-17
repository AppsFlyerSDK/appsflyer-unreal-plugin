// Receives the latent node pins in the Automation tests: dynamic delegates can only bind
// to a UFUNCTION. Not used outside the tests.

#pragma once

#include "CoreMinimal.h"
#include "AppsFlyerRpcTypes.h"
#include "UObject/Object.h"

#include "AppsFlyerTestEventSink.generated.h"

UCLASS(Transient, NotBlueprintable, NotBlueprintType, HideDropdown)
class UAppsFlyerTestEventSink : public UObject
{
	GENERATED_BODY()

public:
	// Latent node pins (AppsFlyerAsyncActions.h).
	UFUNCTION()
	void OnAsyncSuccess(const FAppsFlyerResult& Result);

	UFUNCTION()
	void OnAsyncFailure(const FAppsFlyerResult& Result);

	UFUNCTION()
	void OnAsyncStringSuccess(const FString& Value, const FAppsFlyerStringResult& Result);

	UFUNCTION()
	void OnAsyncStringFailure(const FString& Value, const FAppsFlyerStringResult& Result);

	TArray<FAppsFlyerResult> AsyncSuccesses;
	TArray<FAppsFlyerResult> AsyncFailures;
	TArray<FString> AsyncStringValues;
	TArray<FAppsFlyerStringResult> AsyncStringSuccesses;
	TArray<FAppsFlyerStringResult> AsyncStringFailures;

	bool bAllOnGameThread = true;
};
