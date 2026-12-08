#include "AppsFlyerRpcHelpers.h"

#include "RpcCore/RpcDeepLink.h"
#include "RpcUnreal/AppsFlyerRpcAdapters.h"
#include "RpcUnreal/AppsFlyerRpcConvert.h"

FAppsFlyerDeepLinkResult UAppsFlyerRpcHelpers::ParseDeepLinkResult(const FAppsFlyerCallbackPayload& Payload)
{
	const FAppsFlyerJsonCodec Codec;
	AppsFlyerRpc::JsonValue Data;
	std::string ParseError;
	if (!Codec.parse(AppsFlyerRpcUnreal::ToUtf8(Payload.DataJson), Data, ParseError))
	{
		Data = AppsFlyerRpc::JsonValue::object();
	}

	const AppsFlyerRpc::DeepLinkResult Parsed = AppsFlyerRpc::parseDeepLinkPayload(Data, &Codec);

	FAppsFlyerDeepLinkResult Out;
	switch (Parsed.status)
	{
	case AppsFlyerRpc::DeepLinkStatus::Found:
		Out.Status = EAppsFlyerDeepLinkStatus::Found;
		break;
	case AppsFlyerRpc::DeepLinkStatus::Error:
		Out.Status = EAppsFlyerDeepLinkStatus::Error;
		break;
	case AppsFlyerRpc::DeepLinkStatus::NotFound:
	default:
		Out.Status = EAppsFlyerDeepLinkStatus::NotFound;
		break;
	}
	Out.Error = AppsFlyerRpcUnreal::FromUtf8(Parsed.error);
	Out.DeepLinkJson = AppsFlyerRpcUnreal::FromUtf8(Parsed.deepLink.toJson());
	Out.DeepLink = AppsFlyerRpcUnreal::ToStringMap(Parsed.deepLink);
	return Out;
}
