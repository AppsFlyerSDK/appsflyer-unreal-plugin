//
//  AppsFlyerSDKCallback.h
//
//  Created by AndreyG-AF on 1/31/19.
//  Copyright © 2019 Epic Games, Inc. All rights reserved.
//

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "AppsFlyerConversionData.h"
#include "AppsFlyerRpcTypes.h"
#include "AppsFlyerSDKCallbacks.generated.h"


DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnConversionDataReceived, const FAppsFlyerConversionData&, installData);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnConversionDataRequestFailure, const FString&, error);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnAppsFlyerDeepLinking, const FAppsFlyerDeepLinkResult&, Result);

/**
 * Add to any actor to receive the listener events of the Settings-driven start
 * (Project Settings -> Plugins -> AppsFlyer SDK, dev key set). Events run on the game thread.
 * An event that arrives before any component is in play is delivered to the first one that begins play.
 * A game that registers its own listener through FAppsFlyerApi replaces this route for that listener.
 */
UCLASS(ClassGroup=(AppsFlyerSDK), meta=(BlueprintSpawnableComponent))
class APPSFLYERSDK_API UAppsFlyerSDKCallbacks : public UActorComponent
{
    GENERATED_BODY()
    
public:
    UAppsFlyerSDKCallbacks(const FObjectInitializer& ObjectInitializer);

    /** onConversionDataSuccess: InstallData holds the top-level members of the conversion data. */
    UPROPERTY(BlueprintAssignable, BlueprintCallable, Category = "AppsFlyerSDK")
    FOnConversionDataReceived OnConversionDataReceived;

    /** onConversionDataFail: the error message. */
    UPROPERTY(BlueprintAssignable, BlueprintCallable, Category = "AppsFlyerSDK")
    FOnConversionDataRequestFailure OnConversionDataRequestFailure;

    /** onDeepLinking (Unified Deep Linking), cold and warm start. */
    UPROPERTY(BlueprintAssignable, BlueprintCallable, Category = "AppsFlyerSDK")
    FOnAppsFlyerDeepLinking OnDeepLinking;

protected:
    virtual void BeginPlay() override;
};
