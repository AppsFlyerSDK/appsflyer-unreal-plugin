#include "Sdk7ApiTile.h"

#include "Sdk7PlaygroundPlayerController.h"

#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "GameFramework/Pawn.h"
#include "Generated/AppsFlyerSDKLibrary.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/ConfigCacheIni.h"
#include "UObject/ConstructorHelpers.h"

DEFINE_LOG_CATEGORY(LogSdk7Playground);

namespace
{
const FLinearColor IdleColor(0.10f, 0.32f, 0.85f);
const FLinearColor PendingColor(0.95f, 0.70f, 0.10f);
const FLinearColor SuccessColor(0.10f, 0.75f, 0.30f);
const FLinearColor ErrorColor(0.90f, 0.15f, 0.15f);

// Plate colors are linear and the plates are lit by a bright, near-white scene, so
// they stay deep: the popup colors above wash out to pastel on the floor.
const FLinearColor TileIdleColor(0.012f, 0.035f, 0.16f);
const FLinearColor TilePendingColor(0.30f, 0.13f, 0.0f);
const FLinearColor TileSuccessColor(0.0f, 0.16f, 0.04f);
const FLinearColor TileErrorColor(0.28f, 0.01f, 0.01f);
}

ASdk7ApiTile::ASdk7ApiTile()
{
	PrimaryActorTick.bCanEverTick = true;

	Trigger = CreateDefaultSubobject<UBoxComponent>(TEXT("Trigger"));
	Trigger->SetBoxExtent(FVector(140.f, 140.f, 100.f));
	Trigger->SetCollisionProfileName(TEXT("Trigger"));
	RootComponent = Trigger;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> ShapeMaterial(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));

	Plate = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Plate"));
	Plate->SetupAttachment(Trigger);
	Plate->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Plate->SetRelativeLocation(FVector(0.f, 0.f, -97.f));
	Plate->SetRelativeScale3D(FVector(2.8f, 2.8f, 0.06f));
	if (CubeMesh.Succeeded())
	{
		Plate->SetStaticMesh(CubeMesh.Object);
	}
	if (ShapeMaterial.Succeeded())
	{
		Plate->SetMaterial(0, ShapeMaterial.Object);
	}

	Label = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Label"));
	Label->SetupAttachment(Trigger);
	Label->SetRelativeLocation(FVector(0.f, 0.f, 40.f));
	Label->SetHorizontalAlignment(EHTA_Center);
	Label->SetVerticalAlignment(EVRTA_TextCenter);
	Label->SetWorldSize(34.f);
	Label->SetTextRenderColor(FColor::White);
}

void ASdk7ApiTile::BeginPlay()
{
	Super::BeginPlay();
	PlateMaterial = Plate->CreateDynamicMaterialInstance(0);
	SetTileColor(TileIdleColor);
	Trigger->OnComponentBeginOverlap.AddDynamic(this, &ASdk7ApiTile::OnTileBeginOverlap);
	Trigger->OnComponentEndOverlap.AddDynamic(this, &ASdk7ApiTile::OnTileEndOverlap);
}

void ASdk7ApiTile::SetCall(ESdk7DemoCall InCall, int32 InNumber)
{
	Call = InCall;
	Number = InNumber;
	Label->SetText(FText::FromString(FString::Printf(TEXT("%d. %s"), Number, *MethodName(Call))));
}

FString ASdk7ApiTile::MethodName(ESdk7DemoCall InCall)
{
	switch (InCall)
	{
	case ESdk7DemoCall::Init: return TEXT("init");
	case ESdk7DemoCall::Start: return TEXT("start");
	case ESdk7DemoCall::EnableDebug: return TEXT("enableDebug");
	case ESdk7DemoCall::SetLogLevel: return TEXT("setLogLevel");
	case ESdk7DemoCall::SetCustomerUserId: return TEXT("setCustomerUserId");
	case ESdk7DemoCall::SetConsentData: return TEXT("setConsentData");
	case ESdk7DemoCall::LogEvent: return TEXT("logEvent");
	case ESdk7DemoCall::LogAdRevenue: return TEXT("logAdRevenue");
	case ESdk7DemoCall::GetAppsFlyerUID: return TEXT("getAppsFlyerUID");
	case ESdk7DemoCall::GetSdkVersion: return TEXT("getSdkVersion");
	case ESdk7DemoCall::IsStopped: return TEXT("isStopped");
	case ESdk7DemoCall::AnonymizeUser: return TEXT("anonymizeUser");
	case ESdk7DemoCall::SetCurrencyCode: return TEXT("setCurrencyCode");
	case ESdk7DemoCall::RegisterDeepLinkListener: return TEXT("registerDeepLinkListener");
	case ESdk7DemoCall::PerformDeepLinking: return TEXT("performDeepLinking");
	default: return TEXT("?");
	}
}

void ASdk7ApiTile::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	// Keep the label turned towards the camera so it stays readable.
	if (const APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0))
	{
		const FVector ToCamera = Camera->GetCameraLocation() - Label->GetComponentLocation();
		Label->SetWorldRotation(ToCamera.Rotation());
	}
}

ASdk7PlaygroundPlayerController* ASdk7ApiTile::GetPlayerController() const
{
	return Cast<ASdk7PlaygroundPlayerController>(UGameplayStatics::GetPlayerController(this, 0));
}

void ASdk7ApiTile::OnTileBeginOverlap(UPrimitiveComponent*, AActor* OtherActor, UPrimitiveComponent*, int32, bool,
	const FHitResult&)
{
	const APawn* Pawn = Cast<APawn>(OtherActor);
	if (Pawn && Pawn->IsPlayerControlled())
	{
		UE_LOG(LogSdk7Playground, Display, TEXT("Stepped on tile %d (%s)"), Number, *MethodName(Call));
		if (ASdk7PlaygroundPlayerController* PC = GetPlayerController())
		{
			PC->SetCurrentTile(this);
		}
		Invoke();
	}
}

void ASdk7ApiTile::OnTileEndOverlap(UPrimitiveComponent*, AActor* OtherActor, UPrimitiveComponent*, int32)
{
	const APawn* Pawn = Cast<APawn>(OtherActor);
	if (Pawn && Pawn->IsPlayerControlled())
	{
		if (ASdk7PlaygroundPlayerController* PC = GetPlayerController())
		{
			PC->ClearCurrentTile(this);
		}
	}
}

void ASdk7ApiTile::Invoke()
{
	FAppsFlyerResultDelegate OnResult;
	OnResult.BindUFunction(this, GET_FUNCTION_NAME_CHECKED(ASdk7ApiTile, HandleResult));
	FAppsFlyerStringResultDelegate OnString;
	OnString.BindUFunction(this, GET_FUNCTION_NAME_CHECKED(ASdk7ApiTile, HandleStringResult));
	FAppsFlyerBoolResultDelegate OnBool;
	OnBool.BindUFunction(this, GET_FUNCTION_NAME_CHECKED(ASdk7ApiTile, HandleBoolResult));

	switch (Call)
	{
	case ESdk7DemoCall::Init:
	{
		// Same values as auto-init: the AppsFlyer SDK plugin settings. Read through GConfig
		// because UAppsFlyerSDKSettings is not exported from the plugin module.
		const TCHAR* Section = TEXT("/Script/AppsFlyerSDK.AppsFlyerSDKSettings");
		FString DevKey;
		FString AppleAppId;
		GConfig->GetString(Section, TEXT("appsFlyerDevKey"), DevKey, GEngineIni);
		GConfig->GetString(Section, TEXT("appleAppID"), AppleAppId, GEngineIni);
#if PLATFORM_IOS
		FString DevKeyIOS;
		GConfig->GetString(Section, TEXT("appsFlyerDevKeyIOS"), DevKeyIOS, GEngineIni);
		if (!DevKeyIOS.TrimStartAndEnd().IsEmpty())
		{
			DevKey = DevKeyIOS;
		}
#endif
		DevKey.TrimStartAndEndInline();
		AppleAppId.TrimStartAndEndInline();

		FAppsFlyerInitParams Params;
		Params.DevKey = DevKey;
#if PLATFORM_IOS
		Params.SetAppId(AppleAppId);
#endif
		// The tile text is shown on screen and logged: never print the whole key.
		const FString MaskedKey = DevKey.Len() > 4
			? DevKey.Left(2) + FString::ChrN(DevKey.Len() - 4, TEXT('*')) + DevKey.Right(2)
			: FString(DevKey.IsEmpty() ? TEXT("<empty>") : TEXT("****"));
#if PLATFORM_IOS
		RequestText = FString::Printf(TEXT("devKey = \"%s\"\nappId = \"%s\""), *MaskedKey,
			AppleAppId.IsEmpty() ? TEXT("<empty>") : *AppleAppId);
#else
		// Android sends no appId: the SDK uses the package name.
		RequestText = FString::Printf(TEXT("devKey = \"%s\""), *MaskedKey);
#endif
		UAppsFlyerSDKLibrary::Init(Params, OnResult);
		break;
	}
	case ESdk7DemoCall::Start:
		RequestText = TEXT("awaitResponse = false");
		UAppsFlyerSDKLibrary::Start(false, OnResult);
		break;
	case ESdk7DemoCall::EnableDebug:
		RequestText = TEXT("enabled = true");
		UAppsFlyerSDKLibrary::EnableDebug(true, OnResult);
		break;
	case ESdk7DemoCall::SetLogLevel:
		RequestText = TEXT("logLevel = debug");
		UAppsFlyerSDKLibrary::SetLogLevel(EAppsFlyerLogLevel::Debug, OnResult);
		break;
	case ESdk7DemoCall::SetCustomerUserId:
		RequestText = TEXT("customerId = \"demo_user_42\"");
		UAppsFlyerSDKLibrary::SetCustomerUserId(TEXT("demo_user_42"), OnResult);
		break;
	case ESdk7DemoCall::SetConsentData:
	{
		FAppsFlyerSetConsentDataParams Params;
		Params.bIsUserSubjectToGDPR = true;
		Params.SetHasConsentForDataUsage(true).SetHasConsentForAdsPersonalization(true).SetHasConsentForAdStorage(true);
		RequestText = TEXT("isUserSubjectToGDPR = true\nhasConsentForDataUsage = true\nhasConsentForAdsPersonalization = true\nhasConsentForAdStorage = true");
		UAppsFlyerSDKLibrary::SetConsentData(Params, OnResult);
		break;
	}
	case ESdk7DemoCall::LogEvent:
	{
		FAppsFlyerLogEventParams Params;
		Params.EventName = TEXT("af_purchase");
		Params.SetEventValues({{TEXT("af_revenue"), TEXT("9.99")}, {TEXT("af_currency"), TEXT("USD")}});
		RequestText = TEXT("eventName = \"af_purchase\"\neventValues = {af_revenue: 9.99, af_currency: USD}");
		UAppsFlyerSDKLibrary::LogEvent(Params, OnResult);
		break;
	}
	case ESdk7DemoCall::LogAdRevenue:
	{
		FAppsFlyerLogAdRevenueParams Params;
		Params.MonetizationNetwork = TEXT("ironsource");
		Params.MediationNetwork = EAppsFlyerMediationNetwork::IronSource;
		Params.CurrencyIso4217Code = TEXT("USD");
		Params.Revenue = 0.01;
		Params.SetAdditionalParameters({{TEXT("ad_type"), TEXT("banner")}});
		RequestText = TEXT("monetizationNetwork = \"ironsource\"\nmediationNetwork = ironSource\ncurrency = USD, revenue = 0.01\nadditionalParameters = {ad_type: banner}");
		UAppsFlyerSDKLibrary::LogAdRevenue(Params, OnResult);
		break;
	}
	case ESdk7DemoCall::GetAppsFlyerUID:
		RequestText = TEXT("(no parameters)");
		UAppsFlyerSDKLibrary::GetAppsFlyerUID(OnString);
		break;
	case ESdk7DemoCall::GetSdkVersion:
		RequestText = TEXT("(no parameters)");
		UAppsFlyerSDKLibrary::GetSdkVersion(OnString);
		break;
	case ESdk7DemoCall::IsStopped:
		RequestText = TEXT("(no parameters)");
		UAppsFlyerSDKLibrary::IsStopped(OnBool);
		break;
	case ESdk7DemoCall::AnonymizeUser:
		RequestText = TEXT("shouldAnonymize = false");
		UAppsFlyerSDKLibrary::AnonymizeUser(false, OnResult);
		break;
	case ESdk7DemoCall::SetCurrencyCode:
		RequestText = TEXT("currencyCode = \"USD\"");
		UAppsFlyerSDKLibrary::SetCurrencyCode(TEXT("USD"), OnResult);
		break;
	case ESdk7DemoCall::RegisterDeepLinkListener:
	{
		FAppsFlyerCallbackDelegate OnDeepLinking;
		OnDeepLinking.BindUFunction(this, GET_FUNCTION_NAME_CHECKED(ASdk7ApiTile, HandleListenerEvent));
		RequestText = TEXT("onDeepLinking -> this tile");
		UAppsFlyerSDKLibrary::RegisterDeepLinkListener(OnDeepLinking, OnResult);
		break;
	}
	case ESdk7DemoCall::PerformDeepLinking:
	{
		FAppsFlyerPerformDeepLinkingParams Params;
		Params.Url = TEXT("https://demo.onelink.me/abcd/product?id=42");
		RequestText = TEXT("url = \"https://demo.onelink.me/abcd/product?id=42\"\nshouldTriggerSession = false");
		UAppsFlyerSDKLibrary::PerformDeepLinking(Params, OnResult);
		break;
	}
	default:
		return;
	}

	UE_LOG(LogSdk7Playground, Display, TEXT("-> %s | %s"), *MethodName(Call), *RequestText.Replace(TEXT("\n"), TEXT(", ")));
	SetTileColor(TilePendingColor);
	if (ASdk7PlaygroundPlayerController* PC = GetPlayerController())
	{
		PC->ShowPopup(this, MethodName(Call), RequestText, TEXT("waiting for the response..."), PendingColor);
	}
}

void ASdk7ApiTile::HandleResult(const FAppsFlyerResult& Result)
{
	ShowResponse(Result, FString());
}

void ASdk7ApiTile::HandleStringResult(const FAppsFlyerStringResult& Result)
{
	ShowResponse(Result, Result.bHasValue ? FString::Printf(TEXT("value = \"%s\""), *Result.Value) : TEXT("value = (none)"));
}

void ASdk7ApiTile::HandleBoolResult(const FAppsFlyerBoolResult& Result)
{
	ShowResponse(Result, FString::Printf(TEXT("value = %s"), Result.Value ? TEXT("true") : TEXT("false")));
}

void ASdk7ApiTile::HandleListenerEvent(const FAppsFlyerCallbackPayload& Payload)
{
	UE_LOG(LogSdk7Playground, Display, TEXT("[AF_DeepLink] <- onDeepLinking event (tile listener) | %s"), *Payload.DataJson);
	if (ASdk7PlaygroundPlayerController* PC = GetPlayerController())
	{
		PC->ShowPopup(this, TEXT("onDeepLinking (event)"), TEXT("listener callback"), Payload.DataJson, SuccessColor, true);
	}
}

void ASdk7ApiTile::ShowResponse(const FAppsFlyerResult& Result, const FString& Extra)
{
	FString Response = FString::Printf(TEXT("success = %s\ndata = %s"), Result.bSuccess ? TEXT("true") : TEXT("false"), *Result.DataJson);
	if (!Extra.IsEmpty())
	{
		Response += TEXT("\n") + Extra;
	}
	if (!Result.bSuccess)
	{
		Response += FString::Printf(TEXT("\nerror = %s: %s"), *Result.ErrorCode, *Result.ErrorMessage);
	}

	UE_LOG(LogSdk7Playground, Display, TEXT("<- %s | %s"), *MethodName(Call), *Response.Replace(TEXT("\n"), TEXT(", ")));
	const FLinearColor Color = Result.bSuccess ? SuccessColor : ErrorColor;
	SetTileColor(Result.bSuccess ? TileSuccessColor : TileErrorColor);
	if (ASdk7PlaygroundPlayerController* PC = GetPlayerController())
	{
		PC->ShowPopup(this, MethodName(Call), RequestText, Response, Color);
	}
}

void ASdk7ApiTile::SetTileColor(const FLinearColor& Color)
{
	if (PlateMaterial)
	{
		PlateMaterial->SetVectorParameterValue(TEXT("Color"), Color);
	}
}
