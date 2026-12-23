// SDK 7 playground: lays out one tile per SDK 7 demo call in front of the player start.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "Sdk7PlaygroundGameMode.generated.h"

UCLASS()
class DEMO_API ASdk7PlaygroundGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ASdk7PlaygroundGameMode();

	virtual void StartPlay() override;

private:
	void SpawnTiles();
	/** Darkens the level's checker floor so the white tile labels and the tile colors stand out. */
	void DarkenFloor();
};
