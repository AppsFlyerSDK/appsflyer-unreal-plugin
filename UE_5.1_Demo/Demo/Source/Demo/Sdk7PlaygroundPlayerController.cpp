#include "Sdk7PlaygroundPlayerController.h"

#include "Sdk7ApiTile.h"

#include "AppsFlyerConversionData.h"
#include "AppsFlyerRpcTypes.h"
#include "AppsFlyerSDKCallbacks.h"

#include "Blueprint/WidgetLayoutLibrary.h"
#include "Components/CapsuleComponent.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "HAL/CriticalSection.h"
#include "InputCoreTypes.h"
#include "Misc/DateTime.h"
#include "Misc/OutputDeviceRedirector.h"
#include "Misc/ScopeLock.h"
#include "Styling/CoreStyle.h"
#include "TimerManager.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

/** Keeps the last lines logged by the AppsFlyer categories. Logging can happen on any thread. */
class FSdk7LogCapture final : public FOutputDevice
{
public:
	FSdk7LogCapture()
		: Categories({TEXT("LogAppsFlyerSDK"), TEXT("LogSdk7Playground")})
	{
	}

	virtual void Serialize(const TCHAR* Message, ELogVerbosity::Type Verbosity, const FName& Category) override
	{
		if (!Categories.Contains(Category))
		{
			return;
		}
		const ELogVerbosity::Type Level = static_cast<ELogVerbosity::Type>(Verbosity & ELogVerbosity::VerbosityMask);
		const TCHAR* LevelText = Level <= ELogVerbosity::Error ? TEXT("E") : Level == ELogVerbosity::Warning ? TEXT("W") : Level >= ELogVerbosity::Verbose ? TEXT("V") : TEXT("I");
		FString Text(Message);
		if (Text.Len() > 300)
		{
			Text = Text.Left(300) + TEXT("...");
		}
		const FString Line = FString::Printf(TEXT("%s %s %s: %s"), *FDateTime::Now().ToString(TEXT("%H:%M:%S")), LevelText,
			*Category.ToString().Replace(TEXT("Log"), TEXT(""), ESearchCase::CaseSensitive), *Text);

		FScopeLock Lock(&Mutex);
		Lines.Add(Line);
		if (Lines.Num() > MaxLines)
		{
			Lines.RemoveAt(0, Lines.Num() - MaxLines);
		}
		++Serial;
	}

	virtual bool CanBeUsedOnAnyThread() const override { return true; }
	virtual bool CanBeUsedOnMultipleThreads() const override { return true; }

	/** Returns the newest MaxShown lines if anything changed since KnownSerial. */
	bool Read(uint64& KnownSerial, int32 MaxShown, FString& OutText) const
	{
		FScopeLock Lock(&Mutex);
		if (KnownSerial == Serial)
		{
			return false;
		}
		KnownSerial = Serial;
		const int32 First = FMath::Max(0, Lines.Num() - MaxShown);
		OutText.Reset();
		for (int32 Index = First; Index < Lines.Num(); ++Index)
		{
			if (Index > First)
			{
				OutText += TEXT("\n");
			}
			OutText += Lines[Index];
		}
		return true;
	}

private:
	static constexpr int32 MaxLines = 28;
	const TSet<FName> Categories;
	mutable FCriticalSection Mutex;
	TArray<FString> Lines;
	uint64 Serial = 0;
};

ASdk7PlaygroundPlayerController::ASdk7PlaygroundPlayerController()
{
	// The cursor is shown so a click works like a tap (walk to the point, call the tile again).
	bShowMouseCursor = true;

	AppsFlyerCallbacks = CreateDefaultSubobject<UAppsFlyerSDKCallbacks>(TEXT("AppsFlyerCallbacks"));
}

namespace
{
	FString AfValue(const TMap<FString, FString>& Map, const TCHAR* Key)
	{
		const FString* Value = Map.Find(Key);
		return Value ? *Value : FString(TEXT("-"));
	}
}

void ASdk7PlaygroundPlayerController::HandleDeepLinking(const FAppsFlyerDeepLinkResult& Result)
{
	const TCHAR* Status = Result.Status == EAppsFlyerDeepLinkStatus::Found ? TEXT("FOUND")
		: Result.Status == EAppsFlyerDeepLinkStatus::Error ? TEXT("ERROR") : TEXT("NOT_FOUND");
	UE_LOG(LogSdk7Playground, Display, TEXT("[AF_DeepLink] onDeepLinking: status=%s deferred=%s deep_link_value=%s media_source=%s campaign=%s%s"),
		Status, *AfValue(Result.DeepLink, TEXT("is_deferred")), *AfValue(Result.DeepLink, TEXT("deep_link_value")),
		*AfValue(Result.DeepLink, TEXT("media_source")), *AfValue(Result.DeepLink, TEXT("campaign")),
		Result.Error.IsEmpty() ? TEXT("") : *FString::Printf(TEXT(" error=%s"), *Result.Error));
	UE_LOG(LogSdk7Playground, Display, TEXT("[AF_DeepLink] onDeepLinking payload: %s"), *Result.DeepLinkJson);
}

void ASdk7PlaygroundPlayerController::HandleConversionData(const FAppsFlyerConversionData& Data)
{
	const TMap<FString, FString>& Install = Data.InstallData;
	UE_LOG(LogSdk7Playground, Display, TEXT("[AF_DeepLink] onConversionDataSuccess: af_status=%s is_first_launch=%s deep_link_value=%s media_source=%s campaign=%s"),
		*AfValue(Install, TEXT("af_status")), *AfValue(Install, TEXT("is_first_launch")), *AfValue(Install, TEXT("deep_link_value")),
		*AfValue(Install, TEXT("media_source")), *AfValue(Install, TEXT("campaign")));
	FString All;
	for (const TPair<FString, FString>& Pair : Install)
	{
		All += FString::Printf(TEXT("%s%s=%s"), All.IsEmpty() ? TEXT("") : TEXT(", "), *Pair.Key, *Pair.Value);
	}
	UE_LOG(LogSdk7Playground, Display, TEXT("[AF_DeepLink] onConversionDataSuccess payload: %s"), *All);
}

void ASdk7PlaygroundPlayerController::HandleConversionDataFailure(const FString& Error)
{
	UE_LOG(LogSdk7Playground, Warning, TEXT("[AF_DeepLink] onConversionDataFail: %s"), *Error);
}

void ASdk7PlaygroundPlayerController::BeginDestroy()
{
	StopLogCapture();
	Super::BeginDestroy();
}

void ASdk7PlaygroundPlayerController::BeginPlay()
{
	// Bind before Super::BeginPlay: the component replays early events from its own BeginPlay.
	AppsFlyerCallbacks->OnDeepLinking.AddDynamic(this, &ASdk7PlaygroundPlayerController::HandleDeepLinking);
	AppsFlyerCallbacks->OnConversionDataReceived.AddDynamic(this, &ASdk7PlaygroundPlayerController::HandleConversionData);
	AppsFlyerCallbacks->OnConversionDataRequestFailure.AddDynamic(this, &ASdk7PlaygroundPlayerController::HandleConversionDataFailure);

	Super::BeginPlay();

	if (IsLocalController() && !LogCapture)
	{
		// Show everything the plugin logs, including the SDK 7 request/response lines at Verbose.
		ConsoleCommand(TEXT("log LogAppsFlyerSDK Verbose"));
		ConsoleCommand(TEXT("log LogSdk7Playground Verbose"));
		LogCapture = MakeShared<FSdk7LogCapture>();
		GLog->AddOutputDevice(LogCapture.Get());
	}

	// Set up the playground UI on the next tick, after the level's actors have run BeginPlay.
	// RemoveAllWidgets clears anything they added, so nothing covers the playground.
	GetWorldTimerManager().SetTimerForNextTick([this]()
	{
		UE_LOG(LogSdk7Playground, Display, TEXT("Playground ready. Pawn: %s, %s layout"),
			GetPawn() ? *GetPawn()->GetName() : TEXT("none"), IsPortrait() ? TEXT("portrait") : TEXT("landscape"));
		UWidgetLayoutLibrary::RemoveAllWidgets(this);

		// Taps walk the character, so the default virtual joysticks are not needed (and would eat taps).
		ActivateTouchInterface(nullptr);

		FInputModeGameAndUI InputMode;
		InputMode.SetHideCursorDuringCapture(false);
		InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		SetInputMode(InputMode);
		bShowMouseCursor = true;

		ShowHint();
		ShowLogPanel();
	});
}

void ASdk7PlaygroundPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	RemoveWidget(PopupWidget);
	RemoveWidget(HintWidget);
	RemoveWidget(LogWidget);
	LogBody.Reset();
	LogText.Reset();
	StopLogCapture();
	Super::EndPlay(EndPlayReason);
}

bool ASdk7PlaygroundPlayerController::IsPortrait() const
{
#if PLATFORM_IOS || PLATFORM_ANDROID
	return true;
#else
	FVector2D Size = FVector2D::ZeroVector;
	if (const UWorld* World = GetWorld())
	{
		if (const UGameViewportClient* Viewport = World->GetGameViewport())
		{
			Viewport->GetViewportSize(Size);
		}
	}
	return Size.X > 0.f && Size.Y > Size.X;
#endif
}

void ASdk7PlaygroundPlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);

	if (WasInputKeyJustPressed(EKeys::L))
	{
		ToggleLogPanel();
	}
	FString NewLogText;
	if (LogCapture && LogText.IsValid() && LogCapture->Read(ShownLogSerial, IsPortrait() ? 12 : 28, NewLogText))
	{
		LogText->SetText(FText::FromString(NewLogText));
	}

	APawn* ControlledPawn = GetPawn();
	if (!ControlledPawn)
	{
		return;
	}

	// Taps (touch) and clicks (mouse). Taps on the popup or log panel are handled by those widgets.
	float TouchX = 0.f;
	float TouchY = 0.f;
	bool bTouchDown = false;
	GetInputTouchState(ETouchIndex::Touch1, TouchX, TouchY, bTouchDown);
	if (bTouchDown && !bTouchWasDown)
	{
		HandlePointer(FVector2D(TouchX, TouchY));
	}
	bTouchWasDown = bTouchDown;

	float MouseX = 0.f;
	float MouseY = 0.f;
	if (WasInputKeyJustPressed(EKeys::LeftMouseButton) && GetMousePosition(MouseX, MouseY))
	{
		HandlePointer(FVector2D(MouseX, MouseY));
	}

	// Keyboard and gamepad. The camera looks along +X, so forward is +X and right is +Y.
	FVector Direction = FVector::ZeroVector;
	if (IsInputKeyDown(EKeys::W) || IsInputKeyDown(EKeys::Up)) { Direction.X += 1.f; }
	if (IsInputKeyDown(EKeys::S) || IsInputKeyDown(EKeys::Down)) { Direction.X -= 1.f; }
	if (IsInputKeyDown(EKeys::D) || IsInputKeyDown(EKeys::Right)) { Direction.Y += 1.f; }
	if (IsInputKeyDown(EKeys::A) || IsInputKeyDown(EKeys::Left)) { Direction.Y -= 1.f; }
	Direction.X += GetInputAnalogKeyState(EKeys::Gamepad_LeftY);
	Direction.Y += GetInputAnalogKeyState(EKeys::Gamepad_LeftX);

	if (!Direction.IsNearlyZero(0.1f))
	{
		bHasMoveTarget = false; // Direct control wins over walking to a tapped point.
		ControlledPawn->AddMovementInput(Direction.GetClampedToMaxSize(1.f));
	}
	else if (bHasMoveTarget)
	{
		FVector ToTarget = MoveTarget - ControlledPawn->GetActorLocation();
		ToTarget.Z = 0.f;
		if (ToTarget.Size() < 25.f)
		{
			bHasMoveTarget = false;
		}
		else
		{
			ControlledPawn->AddMovementInput(ToTarget.GetSafeNormal());
		}
	}

	if ((WasInputKeyJustPressed(EKeys::E) || WasInputKeyJustPressed(EKeys::Enter)) && CurrentTile.IsValid())
	{
		CurrentTile->Invoke();
	}
}

void ASdk7PlaygroundPlayerController::HandlePointer(const FVector2D& ScreenPosition)
{
	const ACharacter* PlayerCharacter = Cast<ACharacter>(GetPawn());
	if (!PlayerCharacter)
	{
		return;
	}

	FVector RayOrigin;
	FVector RayDirection;
	if (!DeprojectScreenPositionToWorld(ScreenPosition.X, ScreenPosition.Y, RayOrigin, RayDirection) || RayDirection.Z > -0.01f)
	{
		return;
	}

	// Where the ray meets the floor under the character's feet.
	const float FloorZ = PlayerCharacter->GetActorLocation().Z - PlayerCharacter->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const FVector Point = RayOrigin + RayDirection * ((FloorZ - RayOrigin.Z) / RayDirection.Z);

	ASdk7ApiTile* TappedTile = nullptr;
	for (TActorIterator<ASdk7ApiTile> It(GetWorld()); It; ++It)
	{
		const FVector Offset = Point - It->GetActorLocation();
		if (FMath::Abs(Offset.X) <= 140.f && FMath::Abs(Offset.Y) <= 140.f)
		{
			TappedTile = *It;
			break;
		}
	}

	if (TappedTile && TappedTile == CurrentTile.Get())
	{
		TappedTile->Invoke(); // Already standing on it: call again.
		return;
	}

	// Walk to the tile's centre, or to the tapped point. Stepping on a tile calls it.
	MoveTarget = TappedTile ? TappedTile->GetActorLocation() : Point;
	bHasMoveTarget = true;
}

void ASdk7PlaygroundPlayerController::SetCurrentTile(ASdk7ApiTile* Tile)
{
	CurrentTile = Tile;
}

void ASdk7PlaygroundPlayerController::ClearCurrentTile(ASdk7ApiTile* Tile)
{
	if (CurrentTile.Get() == Tile)
	{
		CurrentTile.Reset();
	}
	if (PopupTile.Get() == Tile)
	{
		HidePopup();
	}
}

void ASdk7PlaygroundPlayerController::ShowPopup(ASdk7ApiTile* Tile, const FString& Title, const FString& Request,
	const FString& Response, const FLinearColor& Accent, bool bForce)
{
	if (!bForce && CurrentTile.Get() != Tile)
	{
		return; // A late response for a tile the player already left.
	}
	UGameViewportClient* Viewport = GetWorld() ? GetWorld()->GetGameViewport() : nullptr;
	if (!Viewport)
	{
		return;
	}

	RemoveWidget(PopupWidget);
	PopupTile = Tile;

	const bool bPortrait = IsPortrait();
	const FSlateFontInfo TitleFont = FCoreStyle::GetDefaultFontStyle("Bold", bPortrait ? 20 : 26);
	const FSlateFontInfo HeaderFont = FCoreStyle::GetDefaultFontStyle("Bold", 12);
	const FSlateFontInfo BodyFont = FCoreStyle::GetDefaultFontStyle("Mono", bPortrait ? 12 : 14);
	const FLinearColor Dim(0.75f, 0.75f, 0.8f);
	TWeakObjectPtr<ASdk7ApiTile> WeakTile = Tile;
	TWeakObjectPtr<ASdk7PlaygroundPlayerController> WeakThis = this;

	PopupWidget =
		SNew(SBox)
		.HAlign(bPortrait ? HAlign_Fill : HAlign_Center)
		.VAlign(bPortrait ? VAlign_Center : VAlign_Bottom)
		.Padding(bPortrait ? FMargin(16.f, 0.f) : FMargin(0.f, 0.f, 0.f, 60.f))
		.Visibility(EVisibility::SelfHitTestInvisible) // Only the panel itself takes taps.
		[
			SNew(SBorder)
			.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor(Accent)
			.Padding(4.f)
			[
				SNew(SBorder)
				.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
				.BorderBackgroundColor(FLinearColor(0.02f, 0.02f, 0.04f, 0.94f))
				.Padding(FMargin(20.f, 14.f))
				[
					SNew(SBox)
					.MinDesiredWidth(bPortrait ? 0.f : 620.f)
					.MaxDesiredWidth(bPortrait ? 10000.f : 760.f)
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 10.f)
						[
							SNew(STextBlock).Text(FText::FromString(Title)).Font(TitleFont).ColorAndOpacity(Accent)
						]
						+ SVerticalBox::Slot().AutoHeight()
						[
							SNew(STextBlock).Text(FText::FromString(TEXT("REQUEST"))).Font(HeaderFont).ColorAndOpacity(Dim)
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 2.f, 0.f, 10.f)
						[
							SNew(STextBlock).Text(FText::FromString(Request)).Font(BodyFont).AutoWrapText(true)
						]
						+ SVerticalBox::Slot().AutoHeight()
						[
							SNew(STextBlock).Text(FText::FromString(TEXT("RESPONSE"))).Font(HeaderFont).ColorAndOpacity(Dim)
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 2.f, 0.f, 12.f)
						[
							SNew(STextBlock).Text(FText::FromString(Response)).Font(BodyFont).AutoWrapText(true)
						]
						+ SVerticalBox::Slot().AutoHeight()
						[
							SNew(SHorizontalBox)
							+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 12.f, 0.f)
							[
								SNew(SButton)
								.ContentPadding(FMargin(18.f, 8.f))
								.OnClicked_Lambda([WeakTile]()
								{
									if (WeakTile.IsValid())
									{
										WeakTile->Invoke();
									}
									return FReply::Handled();
								})
								[
									SNew(STextBlock).Text(FText::FromString(TEXT("Call again")))
								]
							]
							+ SHorizontalBox::Slot().AutoWidth()
							[
								SNew(SButton)
								.ContentPadding(FMargin(18.f, 8.f))
								.OnClicked_Lambda([WeakThis]()
								{
									if (WeakThis.IsValid())
									{
										WeakThis->HidePopup();
									}
									return FReply::Handled();
								})
								[
									SNew(STextBlock).Text(FText::FromString(TEXT("Close")))
								]
							]
						]
					]
				]
			]
		];
	Viewport->AddViewportWidgetContent(PopupWidget.ToSharedRef(), 20);
}

void ASdk7PlaygroundPlayerController::HidePopup()
{
	RemoveWidget(PopupWidget);
	PopupTile.Reset();
}

void ASdk7PlaygroundPlayerController::ShowHint()
{
	UGameViewportClient* Viewport = GetWorld() ? GetWorld()->GetGameViewport() : nullptr;
	if (!Viewport || HintWidget.IsValid())
	{
		return;
	}
#if PLATFORM_IOS || PLATFORM_ANDROID
	const TCHAR* Hint = TEXT("AppsFlyer SDK 7 playground\nTap a tile to walk there and call the API. Tap it again to repeat.");
#else
	const TCHAR* Hint = TEXT("AppsFlyer SDK 7 playground    WASD / arrows or click: move    step on a tile: call the API    E or click the tile: call again    L: logs");
#endif
	HintWidget =
		SNew(SBox)
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Top)
		.Padding(FMargin(16.f, 20.f, 16.f, 0.f))
		.Visibility(EVisibility::HitTestInvisible)
		[
			SNew(SBorder)
			.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor(FLinearColor(0.f, 0.f, 0.f, 0.6f))
			.Padding(FMargin(16.f, 8.f))
			[
				SNew(STextBlock)
				.Text(FText::FromString(Hint))
				.Font(FCoreStyle::GetDefaultFontStyle("Regular", IsPortrait() ? 12 : 14))
				.Justification(ETextJustify::Center)
				.AutoWrapText(true)
			]
		];
	Viewport->AddViewportWidgetContent(HintWidget.ToSharedRef(), 10);
}

void ASdk7PlaygroundPlayerController::ToggleLogPanel()
{
	if (LogBody.IsValid())
	{
		LogBody->SetVisibility(LogBody->GetVisibility() == EVisibility::Collapsed ? EVisibility::HitTestInvisible : EVisibility::Collapsed);
	}
}

void ASdk7PlaygroundPlayerController::ShowLogPanel()
{
	UGameViewportClient* Viewport = GetWorld() ? GetWorld()->GetGameViewport() : nullptr;
	if (!Viewport || LogWidget.IsValid())
	{
		return;
	}

	// Landscape (desktop): a column on the right. Portrait (phone): a strip along the bottom.
	const bool bPortrait = IsPortrait();
	TWeakObjectPtr<ASdk7PlaygroundPlayerController> WeakThis = this;

	LogWidget =
		SNew(SBox)
		.HAlign(bPortrait ? HAlign_Fill : HAlign_Right)
		.VAlign(bPortrait ? VAlign_Bottom : VAlign_Top)
		.Padding(bPortrait ? FMargin(8.f, 0.f, 8.f, 24.f) : FMargin(0.f, 70.f, 16.f, 0.f))
		.Visibility(EVisibility::SelfHitTestInvisible)
		[
			SNew(SBorder)
			.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor(FLinearColor(0.f, 0.f, 0.f, 0.7f))
			.Padding(FMargin(10.f, 6.f))
			[
				SNew(SBox)
				.WidthOverride(bPortrait ? FOptionalSize() : FOptionalSize(560.f))
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()
					[
						// Tap the header to fold or unfold the log lines.
						SNew(SButton)
						.ButtonStyle(FCoreStyle::Get(), "NoBorder")
						.OnClicked_Lambda([WeakThis]()
						{
							if (WeakThis.IsValid())
							{
								WeakThis->ToggleLogPanel();
							}
							return FReply::Handled();
						})
						[
							SNew(STextBlock)
							.Text(FText::FromString(TEXT("AppsFlyer logs (SDK 7, SDK 6 plugin, demo)    tap to fold")))
							.Font(FCoreStyle::GetDefaultFontStyle("Bold", 12))
							.ColorAndOpacity(FLinearColor(0.75f, 0.75f, 0.8f))
						]
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 4.f, 0.f, 0.f)
					[
						SAssignNew(LogBody, SBox)
						.Visibility(EVisibility::HitTestInvisible)
						[
							SAssignNew(LogText, STextBlock)
							.Font(FCoreStyle::GetDefaultFontStyle("Mono", bPortrait ? 9 : 10))
							.AutoWrapText(true)
						]
					]
				]
			]
		];
	Viewport->AddViewportWidgetContent(LogWidget.ToSharedRef(), 15);
	ShownLogSerial = 0;
}

void ASdk7PlaygroundPlayerController::StopLogCapture()
{
	if (LogCapture)
	{
		if (GLog)
		{
			GLog->RemoveOutputDevice(LogCapture.Get());
		}
		LogCapture.Reset();
	}
}

void ASdk7PlaygroundPlayerController::RemoveWidget(TSharedPtr<SWidget>& Widget)
{
	if (!Widget.IsValid())
	{
		return;
	}
	if (UWorld* World = GetWorld())
	{
		if (UGameViewportClient* Viewport = World->GetGameViewport())
		{
			Viewport->RemoveViewportWidgetContent(Widget.ToSharedRef());
		}
	}
	Widget.Reset();
}
