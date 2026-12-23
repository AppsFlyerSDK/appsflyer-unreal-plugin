// Unreal side of the SDK 7 RPC path: owns the core client and adapts it to Unreal types.
// The generated FAppsFlyerApi and UAppsFlyerSDKLibrary call into this namespace.

#pragma once

#include "CoreMinimal.h"
#include "AppsFlyerRpcTypes.h"
#include "RpcCore/RpcJson.h"
#include "RpcCore/RpcTypes.h"
#include "RpcUnreal/AppsFlyerRpcConvert.h"

#include <memory>
#include <string>

namespace AppsFlyerRpc
{
	class RpcClient;
}

class FAppsFlyerStubTransport;

namespace AppsFlyerRpcUnreal
{
	// Creates the client. Called from FAppsFlyerSDK::StartupModule. Android uses the JNI
	// transport, iOS the AppsFlyerRPC bridge, and the editor the stub transport.
	void Startup();
	// Stops the worker and releases the client. Calls made afterwards fail with not_started.
	void Shutdown();
	bool IsStarted();

	std::shared_ptr<AppsFlyerRpc::RpcClient> GetClient();
	// The stub transport, for the demo and Automation tests. Null before Startup and on Android and iOS.
	std::shared_ptr<FAppsFlyerStubTransport> GetStubTransport();

	// Runs `Method` and completes `OnComplete` once on the game thread.
	void ExecuteRaw(const char* Method, const AppsFlyerRpc::JsonValue& PublicParams,
	                AppsFlyerRpc::Completion OnComplete);

	template <typename ResultT>
	TAppsFlyerTask<ResultT> Execute(const char* Method, const AppsFlyerRpc::JsonValue& PublicParams,
	                                TFunction<void(const ResultT&)> OnComplete)
	{
		TSharedRef<TAppsFlyerTaskState<ResultT>, ESPMode::ThreadSafe> State =
			MakeShared<TAppsFlyerTaskState<ResultT>, ESPMode::ThreadSafe>();
		State->AddCompletion(MoveTemp(OnComplete));
		ExecuteRaw(Method, PublicParams, [State](const AppsFlyerRpc::RpcResult& Result) {
			ResultT Converted;
			ToResult(Result, Converted);
			State->Finish(Converted);
		});
		return TAppsFlyerTask<ResultT>(State);
	}

	using FCallback = TFunction<void(const FAppsFlyerCallbackPayload&)>;

	// Listener callbacks keyed by the schema's public callback name.
	class FCallbacks
	{
	public:
		void Add(const char* Name, FCallback Callback) { Entries.Emplace(Name, MoveTemp(Callback)); }
		const TArray<TPair<std::string, FCallback>>& Get() const { return Entries; }

	private:
		TArray<TPair<std::string, FCallback>> Entries;
	};

	FAppsFlyerTask RegisterListener(const char* Method, FCallbacks Callbacks,
	                                TFunction<void(const FAppsFlyerResult&)> OnComplete);

	// Blueprint delegates to C++ callbacks. The delegate is copied; an unbound delegate is a no-op.
	TFunction<void(const FAppsFlyerResult&)> Bind(const FAppsFlyerResultDelegate& Delegate);
	TFunction<void(const FAppsFlyerStringResult&)> Bind(const FAppsFlyerStringResultDelegate& Delegate);
	TFunction<void(const FAppsFlyerBoolResult&)> Bind(const FAppsFlyerBoolResultDelegate& Delegate);
	FCallback Bind(const FAppsFlyerCallbackDelegate& Delegate);
}
