// Receives UAppsFlyerSDKCallbacks broadcasts in the Automation tests: dynamic delegates
// can only bind to a UFUNCTION. Not used outside the tests.

#pragma once

#include "CoreMinimal.h"
#include "AppsFlyerConversionData.h"
#include "AppsFlyerRpcTypes.h"
#include "UObject/Object.h"

#include "AppsFlyerTestEventSink.generated.h"

UCLASS(Transient, NotBlueprintable, NotBlueprintType, HideDropdown)
class UAppsFlyerTestEventSink : public UObject
{
	GENERATED_BODY()

public:
	UFUNCTION()
	void OnConversion(const FAppsFlyerConversionData& Data);

	UFUNCTION()
	void OnConversionFailure(const FString& Error);

	UFUNCTION()
	void OnDeepLink(const FAppsFlyerDeepLinkResult& Result);

	TArray<FAppsFlyerConversionData> Conversions;
	TArray<FString> Failures;
	TArray<FAppsFlyerDeepLinkResult> DeepLinks;
	bool bAllOnGameThread = true;
};
