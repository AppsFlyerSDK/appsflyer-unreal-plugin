// Fill out your copyright notice in the Description page of Project Settings.
//
//

#pragma once

#include "AppsFlyerSDKSettings.generated.h"

UCLASS(config = Engine, defaultconfig)
class UAppsFlyerSDKSettings : public UObject
{
    GENERATED_BODY()

public:
    UAppsFlyerSDKSettings(const FObjectInitializer& ObjectInitializer);

    // AppsFlyer Dev Key
    UPROPERTY(Config, EditAnywhere, Category = "AppsFlyer", meta = (DisplayName = "AppsFlyer Dev Key"))
    FString appsFlyerDevKey;

	// AppsFlyer Dev Key for IOS. Leave blank if you want to use the same key from "AppsFlyer Dev Key" setting.
	UPROPERTY(Config, EditAnywhere, Category = "AppsFlyer", meta = (DisplayName = "AppsFlyer Dev Key IOS (Leave blank if same as above)"))
	FString appsFlyerDevKeyIOS;
    
    // Apple App ID
    UPROPERTY(Config, EditAnywhere, Category = "AppsFlyer", meta = (DisplayName = "Apple App ID"))
    FString appleAppID;

    // runs AppsFlyer SDK in the debug mode
	UPROPERTY(Config, EditAnywhere, config, Category = "AppsFlyer")
	bool bIsDebug;

    // AppsFlyer The currency code is a 3 letter code according to ISO standards
    UPROPERTY(Config, EditAnywhere, Category = "AppsFlyer", meta = (DisplayName = "Currency Code(Only iOS)"))
    FString currencyCode;

    // Disable SKAdNetwork
    UPROPERTY(Config, EditAnywhere, config, Category = "AppsFlyer", meta = (DisplayName = "Disable SKAdNetwork(Only iOS)"))
    bool bDisableSKAdNetwork;

     // Enable AppsFlyerSDK automatic start
    UPROPERTY(Config, EditAnywhere, config, Category = "AppsFlyer", meta = (DisplayName = "Automatically start the AppsFlyer SDK"))
    bool bEnableAutoStart;

    UPROPERTY(Config, EditAnywhere, config, Category = "AppsFlyer", meta = (DisplayName = "Instruct the SDK to collect the TCF data from the device"))
    bool bEnableTCFDataCollection;

    // Disable AppSetId collection on Android
    UPROPERTY(Config, EditAnywhere, config, Category = "AppsFlyer", meta = (DisplayName = "Disable AppSetId collection (Android only)"))
    bool bDisableAppSetId;

    // The SDK does not look up the deferred deep link on its own: call performDeferredDeepLinking when ready
    UPROPERTY(Config, EditAnywhere, config, Category = "AppsFlyer", meta = (DisplayName = "Disable automatic deferred deep link", ToolTip = "The SDK does not look up the deferred deep link after init. Call performDeferredDeepLinking when the game is ready."))
    bool bDisableAutomaticDeferredDeepLink;
};
