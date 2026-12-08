// SDK 7 playground: a little character made of engine basic shapes, with a top-down camera.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Sdk7PlaygroundCharacter.generated.h"

class UCameraComponent;
class USpringArmComponent;
class UStaticMeshComponent;

UCLASS()
class DEMO_API ASdk7PlaygroundCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	ASdk7PlaygroundCharacter();

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> Body;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> Head;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> Nose;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USpringArmComponent> CameraBoom;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UCameraComponent> Camera;
};
