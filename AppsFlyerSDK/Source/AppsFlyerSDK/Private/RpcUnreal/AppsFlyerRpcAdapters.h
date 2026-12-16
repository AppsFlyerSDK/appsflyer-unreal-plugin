// Unreal implementations of the RPC core interfaces (see RpcCore/RpcInterfaces.h).

#pragma once

#include "CoreMinimal.h"
#include "HAL/CriticalSection.h"
#include "RpcCore/RpcInterfaces.h"

#include <functional>
#include <map>
#include <string>
#include <vector>

/** Runs work on the game thread with AsyncTask. */
class FAppsFlyerGameThreadPoster final : public AppsFlyerRpc::IGameThreadPoster
{
public:
	virtual void post(std::function<void()> work) override;
};

/** Parses JSON with FJsonSerializer. */
class FAppsFlyerJsonCodec final : public AppsFlyerRpc::IJsonCodec
{
public:
	virtual bool parse(const std::string& text, AppsFlyerRpc::JsonValue& out, std::string& error) const override;
};

/**
 * Phase 1 transport. No native SDK is called: every request is logged and answered with a
 * canned response, {"success":true,"data":null} by default. Phase 2 replaces it with the
 * Android and iOS bridges.
 */
class FAppsFlyerStubTransport final : public AppsFlyerRpc::IRpcTransport
{
public:
	explicit FAppsFlyerStubTransport(AppsFlyerRpc::Platform InPlatform);

	// IRpcTransport
	virtual AppsFlyerRpc::Platform platform() const override;
	virtual bool executeBlocking(const std::string& requestJson, std::string& responseJson,
	                             AppsFlyerRpc::RpcError& error) override;
	virtual void setEventSink(std::function<void(const std::string& eventJson)> sink) override;

	void SetPlatform(AppsFlyerRpc::Platform InPlatform);
	/** Answers requests for `WireMethod` with `ResponseJson` until cleared. */
	void SetResponse(const FString& WireMethod, const FString& ResponseJson);
	void ClearResponses();
	/** Delivers an rpcEvent ({"event": name, "data": payload}) as the native side would. */
	void EmitEvent(const FString& EventJson);
	/** Requests received so far, oldest first. */
	TArray<FString> GetRequests() const;
	void ClearRequests();

private:
	mutable FCriticalSection Mutex;
	AppsFlyerRpc::Platform Platform;
	std::map<std::string, std::string> Responses;
	std::vector<std::string> Requests;
	std::function<void(const std::string&)> EventSink;
};
