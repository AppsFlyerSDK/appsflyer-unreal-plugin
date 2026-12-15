//
//  AppsFlyerSDKCallback.cpp
//  af_ue4_example_Index
//
//  Created by AndreyG-AF on 1/31/19.
//  Copyright © 2019 Epic Games, Inc. All rights reserved.
//

#include "AppsFlyerSDKCallbacks.h"

#include "AppsFlyerRpcHelpers.h"
#include "Engine/World.h"
#include "Settings/AppsFlyerCallbacksRouter.h"
#include "TimerManager.h"
#include "UObject/UObjectIterator.h"

UAppsFlyerSDKCallbacks::UAppsFlyerSDKCallbacks(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
{
}

void UAppsFlyerSDKCallbacks::BeginPlay()
{
    Super::BeginPlay();
    AppsFlyerCallbacksRouter::OnComponentBeganPlay(*this);
}

namespace
{
    using FDeliver = TFunction<void(UAppsFlyerSDKCallbacks&)>;

    TArray<FDeliver> GAfPendingEvents;

    // Components in a running game world, not templates or editor-world copies.
    bool AfIsLive(const UAppsFlyerSDKCallbacks& Component)
    {
        if (!IsValid(&Component) || Component.HasAnyFlags(RF_ClassDefaultObject | RF_ArchetypeObject)
            || !Component.HasBegunPlay())
        {
            return false;
        }
        const UWorld* World = Component.GetWorld();
        return World && World->IsGameWorld();
    }

    void AfDispatch(FDeliver Deliver)
    {
        check(IsInGameThread());
        bool bDelivered = false;
        for (TObjectIterator<UAppsFlyerSDKCallbacks> It; It; ++It)
        {
            if (AfIsLive(**It))
            {
                Deliver(**It);
                bDelivered = true;
            }
        }
        if (!bDelivered)
        {
            GAfPendingEvents.Add(MoveTemp(Deliver));
        }
    }

    FString AfErrorMessage(const FAppsFlyerCallbackPayload& Payload)
    {
        if (const FString* Error = Payload.Data.Find(TEXT("error")))
        {
            return *Error;
        }
        return Payload.DataJson;
    }
}

namespace AppsFlyerCallbacksRouter
{
    void OnConversionDataSuccess(const FAppsFlyerCallbackPayload& Payload)
    {
        FAppsFlyerConversionData Data;
        Data.InstallData = Payload.Data;
        AfDispatch([Data](UAppsFlyerSDKCallbacks& Component) { Component.OnConversionDataReceived.Broadcast(Data); });
    }

    void OnConversionDataFail(const FAppsFlyerCallbackPayload& Payload)
    {
        const FString Error = AfErrorMessage(Payload);
        AfDispatch([Error](UAppsFlyerSDKCallbacks& Component) { Component.OnConversionDataRequestFailure.Broadcast(Error); });
    }

    void OnDeepLinking(const FAppsFlyerCallbackPayload& Payload)
    {
        const FAppsFlyerDeepLinkResult Result = UAppsFlyerRpcHelpers::ParseDeepLinkResult(Payload);
        AfDispatch([Result](UAppsFlyerSDKCallbacks& Component) { Component.OnDeepLinking.Broadcast(Result); });
    }

    void OnComponentBeganPlay(UAppsFlyerSDKCallbacks& Component)
    {
        if (GAfPendingEvents.IsEmpty())
        {
            return;
        }
        UWorld* World = Component.GetWorld();
        if (!World || !World->IsGameWorld())
        {
            return;
        }
        // Next tick, so handlers the owner binds in its own BeginPlay are in place.
        TArray<FDeliver> Events = MoveTemp(GAfPendingEvents);
        GAfPendingEvents.Reset();
        TWeakObjectPtr<UAppsFlyerSDKCallbacks> Weak(&Component);
        World->GetTimerManager().SetTimerForNextTick([Weak, Events = MoveTemp(Events)]() mutable {
            UAppsFlyerSDKCallbacks* Target = Weak.Get();
            if (!Target || !AfIsLive(*Target))
            {
                // Gone before the next tick: keep the events for the next component.
                GAfPendingEvents.Insert(MoveTemp(Events), 0);
                return;
            }
            for (FDeliver& Deliver : Events)
            {
                Deliver(*Target);
            }
        });
    }

    int32 NumPending()
    {
        return GAfPendingEvents.Num();
    }

    void Reset()
    {
        GAfPendingEvents.Reset();
    }
}
