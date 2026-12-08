#include "Sdk7PlaygroundGameMode.h"

#include "Sdk7ApiTile.h"
#include "Sdk7PlaygroundCharacter.h"
#include "Sdk7PlaygroundPlayerController.h"

#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerStart.h"

ASdk7PlaygroundGameMode::ASdk7PlaygroundGameMode()
{
	DefaultPawnClass = ASdk7PlaygroundCharacter::StaticClass();
	PlayerControllerClass = ASdk7PlaygroundPlayerController::StaticClass();
}

void ASdk7PlaygroundGameMode::StartPlay()
{
	SpawnTiles();
	Super::StartPlay();
}

void ASdk7PlaygroundGameMode::SpawnTiles()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	FVector Origin = FVector(0.f, 0.f, 92.f);
	for (TActorIterator<APlayerStart> It(World); It; ++It)
	{
		Origin = It->GetActorLocation();
		break;
	}

	// The player start stands one capsule half-height above the floor. (A line trace is not used:
	// it can hit the level's sky sphere far below.)
	const float FloorZ = Origin.Z - 92.f;

	// Five columns, rows going away from the camera (+X), starting a little ahead of the player.
	constexpr int32 Columns = 5;
	constexpr float Spacing = 360.f;
	const int32 Count = static_cast<int32>(ESdk7DemoCall::Count);
	int32 Spawned = 0;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const int32 Row = Index / Columns;
		const int32 Column = Index % Columns;
		const FVector Location(
			Origin.X + 500.f + Row * Spacing,
			Origin.Y + (Column - (Columns - 1) * 0.5f) * Spacing,
			FloorZ + 100.f);

		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (ASdk7ApiTile* Tile = World->SpawnActor<ASdk7ApiTile>(Location, FRotator::ZeroRotator, Params))
		{
			Tile->SetCall(static_cast<ESdk7DemoCall>(Index), Index + 1);
			++Spawned;
		}
	}
	UE_LOG(LogSdk7Playground, Display, TEXT("Spawned %d of %d tiles. Player start %s, floor Z %.0f"), Spawned, Count, *Origin.ToString(), FloorZ);
}
