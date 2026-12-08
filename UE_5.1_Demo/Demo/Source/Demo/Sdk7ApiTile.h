// SDK 7 playground: a floor tile that calls one SDK 7 method when the player steps on it.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AppsFlyerRpcTypes.h"
#include "Sdk7ApiTile.generated.h"

DEMO_API DECLARE_LOG_CATEGORY_EXTERN(LogSdk7Playground, Log, All);

class UBoxComponent;
class UStaticMeshComponent;
class UTextRenderComponent;

/** The SDK 7 methods shown as tiles, in walking order. */
UENUM()
enum class ESdk7DemoCall : uint8
{
	Init,
	Start,
	EnableDebug,
	SetLogLevel,
	SetCustomerUserId,
	SetConsentData,
	LogEvent,
	LogAdRevenue,
	GetAppsFlyerUID,
	GetSdkVersion,
	IsStopped,
	AnonymizeUser,
	SetCurrencyCode,
	RegisterDeepLinkListener,
	PerformDeepLinking,
	Count UMETA(Hidden),
};

UCLASS()
class DEMO_API ASdk7ApiTile : public AActor
{
	GENERATED_BODY()

public:
	ASdk7ApiTile();

	/** Sets which method this tile calls. Call before or right after spawning. */
	void SetCall(ESdk7DemoCall InCall, int32 InNumber);

	/** Calls the method and shows the request in the popup; the response follows when it arrives. */
	void Invoke();

	virtual void Tick(float DeltaSeconds) override;

	static FString MethodName(ESdk7DemoCall Call);

protected:
	virtual void BeginPlay() override;

private:
	UFUNCTION()
	void OnTileBeginOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UFUNCTION()
	void OnTileEndOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex);

	UFUNCTION()
	void HandleResult(const FAppsFlyerResult& Result);

	UFUNCTION()
	void HandleStringResult(const FAppsFlyerStringResult& Result);

	UFUNCTION()
	void HandleBoolResult(const FAppsFlyerBoolResult& Result);

	UFUNCTION()
	void HandleListenerEvent(const FAppsFlyerCallbackPayload& Payload);

	void ShowResponse(const FAppsFlyerResult& Result, const FString& Extra);
	void SetTileColor(const FLinearColor& Color);
	class ASdk7PlaygroundPlayerController* GetPlayerController() const;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UBoxComponent> Trigger;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> Plate;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UTextRenderComponent> Label;

	UPROPERTY()
	TObjectPtr<class UMaterialInstanceDynamic> PlateMaterial;

	ESdk7DemoCall Call = ESdk7DemoCall::Init;
	int32 Number = 0;
	FString RequestText;
};
