// AppsFlyer SDK 7: hand-written helpers next to the generated UAppsFlyerSDKLibrary.

#pragma once

#include "CoreMinimal.h"
#include "AppsFlyerRpcTypes.h"
#include "Kismet/BlueprintFunctionLibrary.h"

#include "AppsFlyerRpcHelpers.generated.h"

UCLASS()
class APPSFLYERSDK_API UAppsFlyerRpcHelpers : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** Reads an onDeepLinking payload. Android and iOS status spellings and error shapes are normalised. */
	UFUNCTION(BlueprintPure, Category = "AppsFlyer|SDK 7", meta = (DisplayName = "Parse Deep Link Result"))
	static FAppsFlyerDeepLinkResult ParseDeepLinkResult(const FAppsFlyerCallbackPayload& Payload);
};
