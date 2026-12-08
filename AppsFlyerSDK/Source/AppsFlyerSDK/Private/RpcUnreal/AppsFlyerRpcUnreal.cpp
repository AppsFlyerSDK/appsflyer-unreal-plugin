#include "RpcUnreal/AppsFlyerRpcUnreal.h"

#include "AppsFlyerSDK.h"
#include "Async/Async.h"
#include "Generated/AppsFlyerPluginMetadata.h"
#include "HAL/CriticalSection.h"
#include "Misc/EngineVersion.h"
#include "Misc/ScopeLock.h"
#include "RpcCore/RpcClient.h"
#include "RpcUnreal/AppsFlyerRpcAdapters.h"

#include <map>

namespace
{
	FCriticalSection GAfRpcMutex;
	std::shared_ptr<AppsFlyerRpc::RpcClient> GAfRpcClient;
	std::shared_ptr<FAppsFlyerStubTransport> GAfRpcStub;

	AppsFlyerRpc::Platform AfDefaultStubPlatform()
	{
#if PLATFORM_ANDROID
		return AppsFlyerRpc::Platform::Android;
#else
		// iOS and the editor. The editor uses the iOS wire names so the demo exercises a real table.
		return AppsFlyerRpc::Platform::Ios;
#endif
	}

	void AfLog(AppsFlyerRpc::LogLevel Level, const std::string& Message)
	{
		const FString Text = AppsFlyerRpcUnreal::FromUtf8(Message);
		switch (Level)
		{
		case AppsFlyerRpc::LogLevel::Error:
			UE_LOG(LogAppsFlyerSDK, Error, TEXT("[SDK7] %s"), *Text);
			break;
		case AppsFlyerRpc::LogLevel::Warning:
			UE_LOG(LogAppsFlyerSDK, Warning, TEXT("[SDK7] %s"), *Text);
			break;
		case AppsFlyerRpc::LogLevel::Info:
			UE_LOG(LogAppsFlyerSDK, Log, TEXT("[SDK7] %s"), *Text);
			break;
		case AppsFlyerRpc::LogLevel::Verbose:
		default:
			UE_LOG(LogAppsFlyerSDK, Verbose, TEXT("[SDK7] %s"), *Text);
			break;
		}
	}

	void AfFailOnGameThread(AppsFlyerRpc::Completion OnComplete)
	{
		if (!OnComplete)
		{
			return;
		}
		AsyncTask(ENamedThreads::GameThread, [OnComplete = MoveTemp(OnComplete)]() {
			OnComplete(AppsFlyerRpc::RpcResult::failure(AppsFlyerRpc::ErrorCode::kNotStarted,
			                                            "AppsFlyer SDK 7 RPC client is not started"));
		});
	}
}

namespace AppsFlyerRpcUnreal
{
	void Startup()
	{
		FScopeLock Lock(&GAfRpcMutex);
		if (GAfRpcClient)
		{
			return;
		}
		GAfRpcStub = std::make_shared<FAppsFlyerStubTransport>(AfDefaultStubPlatform());

		AppsFlyerRpc::ClientConfig Config;
		Config.transport = GAfRpcStub;
		Config.poster = std::make_shared<FAppsFlyerGameThreadPoster>();
		Config.codec = std::make_shared<FAppsFlyerJsonCodec>();
		Config.pluginId = AppsFlyerPluginId;
		Config.pluginVersion = AppsFlyerPluginVersion;
		Config.engineVersionProvider = []() {
			return ToUtf8(FEngineVersion::Current().ToString(EVersionComponent::Patch));
		};
		Config.logger = &AfLog;
		GAfRpcClient = AppsFlyerRpc::RpcClient::create(MoveTemp(Config));

		UE_LOG(LogAppsFlyerSDK, Log, TEXT("[SDK7] RPC client started (schema %s, stub transport, %s)"),
		       *FromUtf8(AppsFlyerRpc::schemaVersion()), *FromUtf8(AppsFlyerRpc::platformName(GAfRpcStub->platform())));
	}

	void Shutdown()
	{
		std::shared_ptr<AppsFlyerRpc::RpcClient> Client;
		{
			FScopeLock Lock(&GAfRpcMutex);
			Client = MoveTemp(GAfRpcClient);
			GAfRpcClient.reset();
			GAfRpcStub.reset();
		}
		if (Client)
		{
			Client->shutdown();
		}
	}

	bool IsStarted()
	{
		FScopeLock Lock(&GAfRpcMutex);
		return GAfRpcClient != nullptr;
	}

	std::shared_ptr<AppsFlyerRpc::RpcClient> GetClient()
	{
		FScopeLock Lock(&GAfRpcMutex);
		return GAfRpcClient;
	}

	std::shared_ptr<FAppsFlyerStubTransport> GetStubTransport()
	{
		FScopeLock Lock(&GAfRpcMutex);
		return GAfRpcStub;
	}

	void ExecuteRaw(const char* Method, const AppsFlyerRpc::JsonValue& PublicParams, AppsFlyerRpc::Completion OnComplete)
	{
		const std::shared_ptr<AppsFlyerRpc::RpcClient> Client = GetClient();
		if (!Client)
		{
			AfFailOnGameThread(MoveTemp(OnComplete));
			return;
		}
		Client->execute(Method, PublicParams, MoveTemp(OnComplete));
	}

	FAppsFlyerTask RegisterListener(const char* Method, FCallbacks Callbacks,
	                                TFunction<void(const FAppsFlyerResult&)> OnComplete)
	{
		TSharedRef<TAppsFlyerTaskState<FAppsFlyerResult>, ESPMode::ThreadSafe> State =
			MakeShared<TAppsFlyerTaskState<FAppsFlyerResult>, ESPMode::ThreadSafe>();
		State->AddCompletion(MoveTemp(OnComplete));
		AppsFlyerRpc::Completion Done = [State](const AppsFlyerRpc::RpcResult& Result) {
			FAppsFlyerResult Converted;
			ToResult(Result, Converted);
			State->Finish(Converted);
		};

		const std::shared_ptr<AppsFlyerRpc::RpcClient> Client = GetClient();
		if (!Client)
		{
			AfFailOnGameThread(MoveTemp(Done));
			return FAppsFlyerTask(State);
		}

		std::map<std::string, AppsFlyerRpc::CallbackHandler> Handlers;
		for (const TPair<std::string, FCallback>& Entry : Callbacks.Get())
		{
			// TFunction is copyable but std::function needs a cheap copy; share one instance.
			TSharedRef<FCallback, ESPMode::ThreadSafe> Callback = MakeShared<FCallback, ESPMode::ThreadSafe>(Entry.Value);
			Handlers[Entry.Key] = [Callback](const AppsFlyerRpc::JsonValue& Payload) {
				if (*Callback)
				{
					(*Callback)(ToPayload(Payload));
				}
			};
		}
		Client->registerListener(Method, Handlers, MoveTemp(Done));
		return FAppsFlyerTask(State);
	}

	TFunction<void(const FAppsFlyerResult&)> Bind(const FAppsFlyerResultDelegate& Delegate)
	{
		return [Delegate](const FAppsFlyerResult& Result) { Delegate.ExecuteIfBound(Result); };
	}

	TFunction<void(const FAppsFlyerStringResult&)> Bind(const FAppsFlyerStringResultDelegate& Delegate)
	{
		return [Delegate](const FAppsFlyerStringResult& Result) { Delegate.ExecuteIfBound(Result); };
	}

	TFunction<void(const FAppsFlyerBoolResult&)> Bind(const FAppsFlyerBoolResultDelegate& Delegate)
	{
		return [Delegate](const FAppsFlyerBoolResult& Result) { Delegate.ExecuteIfBound(Result); };
	}

	FCallback Bind(const FAppsFlyerCallbackDelegate& Delegate)
	{
		return [Delegate](const FAppsFlyerCallbackPayload& Payload) { Delegate.ExecuteIfBound(Payload); };
	}
}
