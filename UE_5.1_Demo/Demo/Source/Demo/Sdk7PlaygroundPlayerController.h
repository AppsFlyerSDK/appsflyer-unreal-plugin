// SDK 7 playground: movement (keyboard, tap/click to walk), the popup that shows a tile's request
// and response, and the on-screen AppsFlyer log panel.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "Sdk7PlaygroundPlayerController.generated.h"

class ASdk7ApiTile;
class FSdk7LogCapture;
class UAppsFlyerSDKCallbacks;
struct FAppsFlyerConversionData;
struct FAppsFlyerDeepLinkResult;
class STextBlock;
class SWidget;

UCLASS()
class DEMO_API ASdk7PlaygroundPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	ASdk7PlaygroundPlayerController();

	void SetCurrentTile(ASdk7ApiTile* Tile);
	/** Hides the popup if it belongs to Tile. */
	void ClearCurrentTile(ASdk7ApiTile* Tile);

	/** Shows the popup for Tile while the player stands on it (bForce shows it anyway, e.g. for listener events). */
	void ShowPopup(ASdk7ApiTile* Tile, const FString& Title, const FString& Request, const FString& Response,
		const FLinearColor& Accent, bool bForce = false);
	void HidePopup();

	virtual void PlayerTick(float DeltaTime) override;
	virtual void BeginDestroy() override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	/** Listener events of the Settings-driven start, logged with an [AF_DeepLink] prefix. */
	UPROPERTY(VisibleAnywhere, Category = "AppsFlyer")
	TObjectPtr<UAppsFlyerSDKCallbacks> AppsFlyerCallbacks;

	UFUNCTION()
	void HandleDeepLinking(const FAppsFlyerDeepLinkResult& Result);
	UFUNCTION()
	void HandleConversionData(const FAppsFlyerConversionData& Data);
	UFUNCTION()
	void HandleConversionDataFailure(const FString& Error);

	/** True on phones, or when the game view is taller than it is wide. */
	bool IsPortrait() const;

	/** Tap or click on the floor: walk there. On the tile the player stands on: call it again. */
	void HandlePointer(const FVector2D& ScreenPosition);
	void ToggleLogPanel();

	void ShowHint();
	void ShowLogPanel();
	void StopLogCapture();
	void RemoveWidget(TSharedPtr<SWidget>& Widget);

	TWeakObjectPtr<ASdk7ApiTile> CurrentTile;
	TWeakObjectPtr<ASdk7ApiTile> PopupTile;
	TSharedPtr<SWidget> PopupWidget;
	TSharedPtr<SWidget> HintWidget;

	bool bHasMoveTarget = false;
	FVector MoveTarget = FVector::ZeroVector;
	bool bTouchWasDown = false;

	/** Copies AppsFlyer log lines (SDK 7, SDK 6 plugin, demo) into the on-screen log panel. */
	TSharedPtr<FSdk7LogCapture> LogCapture;
	TSharedPtr<SWidget> LogWidget;
	TSharedPtr<SWidget> LogBody;
	TSharedPtr<STextBlock> LogText;
	uint64 ShownLogSerial = 0;
};
