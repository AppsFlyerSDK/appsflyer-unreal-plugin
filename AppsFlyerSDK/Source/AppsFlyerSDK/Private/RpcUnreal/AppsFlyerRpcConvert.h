// Conversions between Unreal types and the engine-neutral RPC core.

#pragma once

#include "CoreMinimal.h"
#include "AppsFlyerRpcTypes.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "RpcCore/RpcJson.h"
#include "RpcCore/RpcTypes.h"

#include <string>

namespace AppsFlyerRpcUnreal
{
	std::string ToUtf8(const FString& Value);
	FString FromUtf8(const std::string& Value);

	// Public parameter values used by the generated encoders.
	AppsFlyerRpc::JsonValue ToJson(const FString& Value);
	AppsFlyerRpc::JsonValue ToJson(const TArray<FString>& Value);
	AppsFlyerRpc::JsonValue ToJson(const TMap<FString, FString>& Value);
	AppsFlyerRpc::JsonValue ToJson(const TSharedPtr<FJsonObject>& Value);
	AppsFlyerRpc::JsonValue ToJson(const TSharedPtr<FJsonValue>& Value);

	// Integral numbers that fit in a double exactly become integers; others stay doubles.
	TSharedPtr<FJsonValue> ToUnrealJson(const AppsFlyerRpc::JsonValue& Value);

	// Top-level members of an object: strings as-is, other values as compact JSON.
	TMap<FString, FString> ToStringMap(const AppsFlyerRpc::JsonValue& Object);

	void ToResult(const AppsFlyerRpc::RpcResult& In, FAppsFlyerResult& Out);
	void ToResult(const AppsFlyerRpc::RpcResult& In, FAppsFlyerStringResult& Out);
	void ToResult(const AppsFlyerRpc::RpcResult& In, FAppsFlyerBoolResult& Out);

	FAppsFlyerCallbackPayload ToPayload(const AppsFlyerRpc::JsonValue& Payload);
}
