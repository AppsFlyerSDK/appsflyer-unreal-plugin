#include "RpcUnreal/AppsFlyerRpcConvert.h"

#include <cmath>

namespace AppsFlyerRpcUnreal
{
	std::string ToUtf8(const FString& Value)
	{
		FTCHARToUTF8 Converted(*Value, Value.Len());
		return std::string(Converted.Get(), static_cast<size_t>(Converted.Length()));
	}

	FString FromUtf8(const std::string& Value)
	{
		FUTF8ToTCHAR Converted(Value.data(), static_cast<int32>(Value.size()));
		return FString::ConstructFromPtrSize(Converted.Get(), Converted.Length());
	}

	AppsFlyerRpc::JsonValue ToJson(const FString& Value)
	{
		return AppsFlyerRpc::JsonValue::fromString(ToUtf8(Value));
	}

	AppsFlyerRpc::JsonValue ToJson(const TArray<FString>& Value)
	{
		AppsFlyerRpc::JsonValue Out = AppsFlyerRpc::JsonValue::array();
		for (const FString& Item : Value)
		{
			Out.push(ToJson(Item));
		}
		return Out;
	}

	AppsFlyerRpc::JsonValue ToJson(const TMap<FString, FString>& Value)
	{
		AppsFlyerRpc::JsonValue Out = AppsFlyerRpc::JsonValue::object();
		for (const TPair<FString, FString>& Pair : Value)
		{
			Out.set(ToUtf8(Pair.Key), ToJson(Pair.Value));
		}
		return Out;
	}

	AppsFlyerRpc::JsonValue ToJson(const TSharedPtr<FJsonObject>& Value)
	{
		AppsFlyerRpc::JsonValue Out = AppsFlyerRpc::JsonValue::object();
		if (!Value.IsValid())
		{
			return Out;
		}
		for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : Value->Values)
		{
			Out.set(ToUtf8(Pair.Key), ToJson(Pair.Value));
		}
		return Out;
	}

	AppsFlyerRpc::JsonValue ToJson(const TSharedPtr<FJsonValue>& Value)
	{
		if (!Value.IsValid())
		{
			return AppsFlyerRpc::JsonValue::null();
		}
		switch (Value->Type)
		{
		case EJson::Boolean:
			return AppsFlyerRpc::JsonValue::fromBool(Value->AsBool());
		case EJson::Number:
		{
			const double Number = Value->AsNumber();
			constexpr double MaxExact = 9007199254740992.0;  // 2^53
			if (std::isfinite(Number) && std::trunc(Number) == Number && std::fabs(Number) <= MaxExact)
			{
				return AppsFlyerRpc::JsonValue::fromInt(static_cast<int64_t>(Number));
			}
			return AppsFlyerRpc::JsonValue::fromDouble(Number);
		}
		case EJson::String:
			return ToJson(Value->AsString());
		case EJson::Array:
		{
			AppsFlyerRpc::JsonValue Out = AppsFlyerRpc::JsonValue::array();
			for (const TSharedPtr<FJsonValue>& Item : Value->AsArray())
			{
				Out.push(ToJson(Item));
			}
			return Out;
		}
		case EJson::Object:
			return ToJson(Value->AsObject());
		case EJson::None:
		case EJson::Null:
		default:
			return AppsFlyerRpc::JsonValue::null();
		}
	}

	TSharedPtr<FJsonValue> ToUnrealJson(const AppsFlyerRpc::JsonValue& Value)
	{
		using AppsFlyerRpc::JsonValue;
		switch (Value.type())
		{
		case JsonValue::Type::Bool:
			return MakeShared<FJsonValueBoolean>(Value.asBool());
		case JsonValue::Type::Integer:
			return MakeShared<FJsonValueNumber>(static_cast<double>(Value.asInt()));
		case JsonValue::Type::Double:
			return MakeShared<FJsonValueNumber>(Value.asDouble());
		case JsonValue::Type::String:
			return MakeShared<FJsonValueString>(FromUtf8(Value.asString()));
		case JsonValue::Type::Array:
		{
			TArray<TSharedPtr<FJsonValue>> Items;
			Items.Reserve(static_cast<int32>(Value.size()));
			for (size_t Index = 0; Index < Value.size(); ++Index)
			{
				Items.Add(ToUnrealJson(Value.at(Index)));
			}
			return MakeShared<FJsonValueArray>(Items);
		}
		case JsonValue::Type::Object:
		{
			TSharedPtr<FJsonObject> Object = MakeShared<FJsonObject>();
			for (size_t Index = 0; Index < Value.size(); ++Index)
			{
				Object->SetField(FromUtf8(Value.keyAt(Index)), ToUnrealJson(Value.at(Index)));
			}
			return MakeShared<FJsonValueObject>(Object);
		}
		case JsonValue::Type::Null:
		default:
			return MakeShared<FJsonValueNull>();
		}
	}

	TMap<FString, FString> ToStringMap(const AppsFlyerRpc::JsonValue& Object)
	{
		TMap<FString, FString> Out;
		if (!Object.isObject())
		{
			return Out;
		}
		for (size_t Index = 0; Index < Object.size(); ++Index)
		{
			const AppsFlyerRpc::JsonValue& Member = Object.at(Index);
			Out.Add(FromUtf8(Object.keyAt(Index)), FromUtf8(Member.isString() ? Member.asString() : Member.toJson()));
		}
		return Out;
	}

	void ToResult(const AppsFlyerRpc::RpcResult& In, FAppsFlyerResult& Out)
	{
		Out.bSuccess = In.success;
		Out.DataJson = FromUtf8(In.dataJson);
		Out.ErrorCode = In.hasError ? FromUtf8(In.error.code) : FString();
		Out.ErrorMessage = In.hasError ? FromUtf8(In.error.message) : FString();
	}

	void ToResult(const AppsFlyerRpc::RpcResult& In, FAppsFlyerStringResult& Out)
	{
		ToResult(In, static_cast<FAppsFlyerResult&>(Out));
		Out.bHasValue = In.success && In.hasValue;
		Out.Value = Out.bHasValue ? FromUtf8(In.stringValue) : FString();
	}

	void ToResult(const AppsFlyerRpc::RpcResult& In, FAppsFlyerBoolResult& Out)
	{
		ToResult(In, static_cast<FAppsFlyerResult&>(Out));
		Out.Value = In.success && In.hasValue && In.boolValue;
	}

	FAppsFlyerCallbackPayload ToPayload(const AppsFlyerRpc::JsonValue& Payload)
	{
		FAppsFlyerCallbackPayload Out;
		Out.DataJson = FromUtf8(Payload.toJson());
		Out.Data = ToStringMap(Payload);
		if (Payload.isObject())
		{
			Out.Object = ToUnrealJson(Payload)->AsObject();
		}
		return Out;
	}
}
