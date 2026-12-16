// Android transport for the SDK 7 RPC core: calls the Kotlin bridge
// com.appsflyer.engine.rpc.AppsFlyerEngineRpcBridge over JNI (ThirdParty/Android/appsflyer-engine-rpc-bridge.aar).

#pragma once

#if PLATFORM_ANDROID

#include "CoreMinimal.h"
#include "RpcCore/RpcInterfaces.h"

#include <jni.h>

class FAppsFlyerAndroidTransport final : public AppsFlyerRpc::IRpcTransport
{
public:
	// Looks up the bridge class through the GameActivity class loader. Call on the game thread.
	FAppsFlyerAndroidTransport();
	virtual ~FAppsFlyerAndroidTransport() override;

	// False when the bridge class is missing from the APK; every call then fails with transport_error.
	bool IsAvailable() const { return BridgeClass != nullptr; }

	// IRpcTransport
	virtual AppsFlyerRpc::Platform platform() const override;
	virtual bool executeBlocking(const std::string& requestJson, std::string& responseJson,
	                             AppsFlyerRpc::RpcError& error) override;
	virtual void setEventSink(std::function<void(const std::string& eventJson)> sink) override;

	// Tells the bridge to deliver events (buffered ones first). Call after the core installed its sink.
	void AttachEventSink();
	// Tells the bridge to buffer events again. Call before the core goes away.
	void DetachEventSink();

private:
	void CallStaticVoid(jmethodID Method) const;

	jclass BridgeClass = nullptr;
	jmethodID ExecuteRpcBlockingMethod = nullptr;
	jmethodID AttachSinkMethod = nullptr;
	jmethodID DetachSinkMethod = nullptr;
};

#endif // PLATFORM_ANDROID
