// iOS transport for the SDK 7 RPC core: calls the Swift bridge AppsFlyerUnrealRpcBridge.swift,
// which drives AppsFlyerRPCBridge from AppsFlyerRPC.xcframework (ThirdParty/iOS).

#pragma once

#if PLATFORM_IOS

#include "CoreMinimal.h"
#include "RpcCore/RpcInterfaces.h"

class FAppsFlyerIOSTransport final : public AppsFlyerRpc::IRpcTransport
{
public:
	FAppsFlyerIOSTransport();
	virtual ~FAppsFlyerIOSTransport() override;

	// IRpcTransport
	virtual AppsFlyerRpc::Platform platform() const override;
	// The Swift bridge runs the call on the main queue and waits up to 30 s for the answer.
	virtual bool executeBlocking(const std::string& requestJson, std::string& responseJson,
	                             AppsFlyerRpc::RpcError& error) override;
	virtual void setEventSink(std::function<void(const std::string& eventJson)> sink) override;

	// Installs the bridge event handler. Call after the core installed its sink and before the
	// first call: both go through the main queue in order, so no event is lost.
	void AttachEventSink();
	// Removes the bridge event handler. Call before the core goes away.
	void DetachEventSink();

private:
	FDelegateHandle OpenUrlHandle;
};

#endif // PLATFORM_IOS
