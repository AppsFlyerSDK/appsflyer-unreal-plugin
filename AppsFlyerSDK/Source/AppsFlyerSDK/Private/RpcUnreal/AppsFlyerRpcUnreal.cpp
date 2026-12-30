#include "RpcUnreal/AppsFlyerRpcUnreal.h"

#include "AppsFlyerSDK.h"
#include "Async/Async.h"
#include "Generated/AppsFlyerPluginMetadata.h"
#include "HAL/CriticalSection.h"
#include "Misc/EngineVersion.h"
#include "Misc/ScopeLock.h"
#include "RpcCore/RpcClient.h"
#include "RpcUnreal/AppsFlyerRpcAdapters.h"
#if PLATFORM_ANDROID
#include "RpcUnreal/Android/AppsFlyerAndroidTransport.h"
#elif PLATFORM_IOS
#include "RpcUnreal/IOS/AppsFlyerIOSTransport.h"
#endif

#include <map>

namespace
{
	FCriticalSection GAfRpcMutex;
	std::shared_ptr<AppsFlyerRpc::RpcClient> GAfRpcClient;
	std::shared_ptr<FAppsFlyerStubTransport> GAfRpcStub;
#if PLATFORM_ANDROID
	std::shared_ptr<FAppsFlyerAndroidTransport> GAfRpcAndroid;
#elif PLATFORM_IOS
	std::shared_ptr<FAppsFlyerIOSTransport> GAfRpcIOS;
#endif

#if !PLATFORM_ANDROID && !PLATFORM_IOS
	// The editor and desktop. They use the iOS wire names so the demo exercises a real table.
	AppsFlyerRpc::Platform AfDefaultStubPlatform()
	{
		return AppsFlyerRpc::Platform::Ios;
	}
#endif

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
		AppsFlyerRpc::ClientConfig Config;
#if PLATFORM_ANDROID
		GAfRpcAndroid = std::make_shared<FAppsFlyerAndroidTransport>();
		Config.transport = GAfRpcAndroid;
		const TCHAR* TransportName = TEXT("android transport");
#elif PLATFORM_IOS
		GAfRpcIOS = std::make_shared<FAppsFlyerIOSTransport>();
		Config.transport = GAfRpcIOS;
		const TCHAR* TransportName = TEXT("ios transport");
#else
		// The editor and desktop have no native SDK: the stub answers every call.
		GAfRpcStub = std::make_shared<FAppsFlyerStubTransport>(AfDefaultStubPlatform());
		Config.transport = GAfRpcStub;
		const TCHAR* TransportName = TEXT("stub transport");
		// Once per process: tests restart the client many times.
		static bool bStubWarned = false;
		if (!bStubWarned)
		{
			bStubWarned = true;
			UE_LOG(LogAppsFlyerSDK, Warning,
			       TEXT("[SDK7] No AppsFlyer SDK on this platform: calls succeed without doing anything. "
			            "Test on an Android or iOS device."));
		}
#endif
		Config.poster = std::make_shared<FAppsFlyerGameThreadPoster>();
		Config.codec = std::make_shared<FAppsFlyerJsonCodec>();
		Config.pluginId = AppsFlyerPluginId;
		Config.pluginVersion = AppsFlyerPluginVersion;
		Config.engineVersionProvider = []() {
			return ToUtf8(FEngineVersion::Current().ToString(EVersionComponent::Patch));
		};
		Config.logger = &AfLog;
		const AppsFlyerRpc::Platform Platform = Config.transport->platform();
		GAfRpcClient = AppsFlyerRpc::RpcClient::create(MoveTemp(Config));
#if PLATFORM_ANDROID
		// The client has installed its event sink; events the bridge buffered before now are replayed.
		GAfRpcAndroid->AttachEventSink();
#elif PLATFORM_IOS
		// Queued on the main queue ahead of the first call, so the handler is in place before any event.
		GAfRpcIOS->AttachEventSink();
#endif

		UE_LOG(LogAppsFlyerSDK, Log, TEXT("[SDK7] RPC client started (schema %s, %s, %s)"),
		       *FromUtf8(AppsFlyerRpc::schemaVersion()), TransportName, *FromUtf8(AppsFlyerRpc::platformName(Platform)));
	}

	void Shutdown()
	{
		std::shared_ptr<AppsFlyerRpc::RpcClient> Client;
		{
			FScopeLock Lock(&GAfRpcMutex);
			Client = MoveTemp(GAfRpcClient);
			GAfRpcClient.reset();
			GAfRpcStub.reset();
#if PLATFORM_ANDROID
			if (GAfRpcAndroid)
			{
				GAfRpcAndroid->DetachEventSink();
			}
			GAfRpcAndroid.reset();
#elif PLATFORM_IOS
			if (GAfRpcIOS)
			{
				GAfRpcIOS->DetachEventSink();
			}
			GAfRpcIOS.reset();
#endif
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
