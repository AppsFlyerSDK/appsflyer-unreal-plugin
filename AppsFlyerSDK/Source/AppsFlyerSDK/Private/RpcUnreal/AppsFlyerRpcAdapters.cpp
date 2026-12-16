#include "RpcUnreal/AppsFlyerRpcAdapters.h"

#include "AppsFlyerSDK.h"
#include "Async/Async.h"
#include "Dom/JsonObject.h"
#include "Misc/ScopeLock.h"
#include "RpcUnreal/AppsFlyerRpcConvert.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
	bool ParseUnrealJson(const std::string& Text, TSharedPtr<FJsonValue>& Out)
	{
		const TSharedRef<TJsonReader<TCHAR>> Reader = TJsonReaderFactory<TCHAR>::Create(AppsFlyerRpcUnreal::FromUtf8(Text));
		return FJsonSerializer::Deserialize(Reader, Out) && Out.IsValid();
	}
}

void FAppsFlyerGameThreadPoster::post(std::function<void()> work)
{
	if (!work)
	{
		return;
	}
	AsyncTask(ENamedThreads::GameThread, [Work = MoveTemp(work)]() { Work(); });
}

bool FAppsFlyerJsonCodec::parse(const std::string& text, AppsFlyerRpc::JsonValue& out, std::string& error) const
{
	TSharedPtr<FJsonValue> Parsed;
	if (!ParseUnrealJson(text, Parsed))
	{
		error = "invalid JSON";
		return false;
	}
	out = AppsFlyerRpcUnreal::ToJson(Parsed);
	return true;
}

FAppsFlyerStubTransport::FAppsFlyerStubTransport(AppsFlyerRpc::Platform InPlatform) : Platform(InPlatform) {}

AppsFlyerRpc::Platform FAppsFlyerStubTransport::platform() const
{
	FScopeLock Lock(&Mutex);
	return Platform;
}

bool FAppsFlyerStubTransport::executeBlocking(const std::string& requestJson, std::string& responseJson,
                                              AppsFlyerRpc::RpcError& error)
{
	(void)error;
	std::string Method;
	TSharedPtr<FJsonValue> Request;
	if (ParseUnrealJson(requestJson, Request) && Request->Type == EJson::Object)
	{
		FString MethodName;
		if (Request->AsObject()->TryGetStringField(TEXT("method"), MethodName))
		{
			Method = AppsFlyerRpcUnreal::ToUtf8(MethodName);
		}
	}

	{
		FScopeLock Lock(&Mutex);
		Requests.push_back(requestJson);
		const auto Found = Responses.find(Method);
		responseJson = Found != Responses.end() ? Found->second : std::string("{\"success\":true,\"data\":null}");
	}
	// Method name only: params can carry the dev key and personal data.
	UE_LOG(LogAppsFlyerSDK, Verbose, TEXT("[SDK7 stub] %s"), *AppsFlyerRpcUnreal::FromUtf8(Method));
	return true;
}

void FAppsFlyerStubTransport::setEventSink(std::function<void(const std::string& eventJson)> sink)
{
	FScopeLock Lock(&Mutex);
	EventSink = MoveTemp(sink);
}

void FAppsFlyerStubTransport::SetPlatform(AppsFlyerRpc::Platform InPlatform)
{
	FScopeLock Lock(&Mutex);
	Platform = InPlatform;
}

void FAppsFlyerStubTransport::SetResponse(const FString& WireMethod, const FString& ResponseJson)
{
	FScopeLock Lock(&Mutex);
	Responses[AppsFlyerRpcUnreal::ToUtf8(WireMethod)] = AppsFlyerRpcUnreal::ToUtf8(ResponseJson);
}

void FAppsFlyerStubTransport::ClearResponses()
{
	FScopeLock Lock(&Mutex);
	Responses.clear();
}

void FAppsFlyerStubTransport::EmitEvent(const FString& EventJson)
{
	std::function<void(const std::string&)> Sink;
	{
		FScopeLock Lock(&Mutex);
		Sink = EventSink;
	}
	if (Sink)
	{
		Sink(AppsFlyerRpcUnreal::ToUtf8(EventJson));
	}
}

TArray<FString> FAppsFlyerStubTransport::GetRequests() const
{
	FScopeLock Lock(&Mutex);
	TArray<FString> Out;
	Out.Reserve(static_cast<int32>(Requests.size()));
	for (const std::string& Request : Requests)
	{
		Out.Add(AppsFlyerRpcUnreal::FromUtf8(Request));
	}
	return Out;
}

void FAppsFlyerStubTransport::ClearRequests()
{
	FScopeLock Lock(&Mutex);
	Requests.clear();
}
