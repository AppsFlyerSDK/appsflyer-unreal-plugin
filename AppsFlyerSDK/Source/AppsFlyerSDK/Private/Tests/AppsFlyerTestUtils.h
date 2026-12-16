// Helpers shared by the AppsFlyer Automation tests. Editor only.

#pragma once

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Async/TaskGraphInterfaces.h"
#include "Dom/JsonObject.h"
#include "HAL/PlatformProcess.h"
#include "HAL/PlatformTime.h"
#include "Misc/AutomationTest.h"
#include "RpcUnreal/AppsFlyerRpcAdapters.h"
#include "RpcUnreal/AppsFlyerRpcUnreal.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Settings/AppsFlyerCallbacksRouter.h"

namespace AppsFlyerTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

	// A fresh client, so setPluginInfo is sent again and no earlier request is recorded.
	inline std::shared_ptr<FAppsFlyerStubTransport> Restart(AppsFlyerRpc::Platform Platform)
	{
		AppsFlyerRpcUnreal::Shutdown();
		AppsFlyerRpcUnreal::Startup();
		AppsFlyerCallbacksRouter::Reset();
		std::shared_ptr<FAppsFlyerStubTransport> Stub = AppsFlyerRpcUnreal::GetStubTransport();
		if (Stub)
		{
			Stub->SetPlatform(Platform);
		}
		return Stub;
	}

	// Leaves the editor with the default client, as after module startup.
	inline void RestoreDefault()
	{
		AppsFlyerRpcUnreal::Shutdown();
		AppsFlyerRpcUnreal::Startup();
		AppsFlyerCallbacksRouter::Reset();
	}

	inline TSharedPtr<FJsonObject> ParseObject(const FString& Json)
	{
		TSharedPtr<FJsonObject> Object;
		const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Json);
		if (FJsonSerializer::Deserialize(Reader, Object) && Object.IsValid())
		{
			return Object;
		}
		return nullptr;
	}

	inline FString WireMethod(const FString& RequestJson)
	{
		const TSharedPtr<FJsonObject> Object = ParseObject(RequestJson);
		return Object.IsValid() ? Object->GetStringField(TEXT("method")) : FString();
	}

	inline TArray<FString> WireMethods(const FAppsFlyerStubTransport& Stub)
	{
		TArray<FString> Methods;
		for (const FString& Request : Stub.GetRequests())
		{
			Methods.Add(WireMethod(Request));
		}
		return Methods;
	}

	// The "params" object of the last request for `Method`, or null.
	inline TSharedPtr<FJsonObject> LastParams(const FAppsFlyerStubTransport& Stub, const FString& Method)
	{
		const TArray<FString> Requests = Stub.GetRequests();
		for (int32 Index = Requests.Num() - 1; Index >= 0; --Index)
		{
			const TSharedPtr<FJsonObject> Request = ParseObject(Requests[Index]);
			if (Request.IsValid() && Request->GetStringField(TEXT("method")) == Method)
			{
				const TSharedPtr<FJsonObject>* Params = nullptr;
				return Request->TryGetObjectField(TEXT("params"), Params) ? *Params : nullptr;
			}
		}
		return nullptr;
	}

	// Runs game-thread work (completions, events) until Done() or the timeout.
	inline bool PumpUntil(TFunctionRef<bool()> Done, double TimeoutSeconds = 5.0)
	{
		const double End = FPlatformTime::Seconds() + TimeoutSeconds;
		while (FPlatformTime::Seconds() < End)
		{
			FTaskGraphInterface::Get().ProcessThreadUntilIdle(ENamedThreads::GameThread);
			if (Done())
			{
				return true;
			}
			FPlatformProcess::Sleep(0.005f);
		}
		FTaskGraphInterface::Get().ProcessThreadUntilIdle(ENamedThreads::GameThread);
		return Done();
	}
}

#endif // WITH_DEV_AUTOMATION_TESTS
