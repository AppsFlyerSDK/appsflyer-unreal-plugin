#include "RpcUnreal/Android/AppsFlyerAndroidTransport.h"

#if PLATFORM_ANDROID

#include "AppsFlyerSDK.h"
#include "Android/AndroidJavaEnv.h"
#include "Android/AndroidPlatform.h"
#include "HAL/CriticalSection.h"
#include "Misc/ScopeLock.h"

namespace
{
	constexpr const char* AfBridgeClassName = "com/appsflyer/engine/rpc/AppsFlyerEngineRpcBridge";

	// The JNI callback below has no transport pointer, so the sink lives here.
	FCriticalSection GAfEventSinkMutex;
	std::function<void(const std::string&)> GAfEventSink;

	// Clears a pending Java exception and returns its description.
	FString AfTakeJavaException(JNIEnv* Env)
	{
		if (!Env->ExceptionCheck())
		{
			return FString();
		}
		jthrowable Throwable = Env->ExceptionOccurred();
		Env->ExceptionClear();
		FString Description = TEXT("Java exception");
		if (Throwable)
		{
			jclass ThrowableClass = Env->GetObjectClass(Throwable);
			jmethodID ToString = Env->GetMethodID(ThrowableClass, "toString", "()Ljava/lang/String;");
			if (ToString)
			{
				jstring Text = static_cast<jstring>(Env->CallObjectMethod(Throwable, ToString));
				if (Env->ExceptionCheck())
				{
					Env->ExceptionClear();
				}
				else if (Text)
				{
					Description = FJavaHelper::FStringFromLocalRef(Env, Text);
				}
			}
			Env->DeleteLocalRef(ThrowableClass);
			Env->DeleteLocalRef(Throwable);
		}
		return Description;
	}

	std::string AfToUtf8(const FString& Text)
	{
		const FTCHARToUTF8 Converted(*Text);
		return std::string(Converted.Get(), Converted.Length());
	}

	FString AfFromUtf8(const std::string& Text)
	{
		const FUTF8ToTCHAR Converted(Text.data(), static_cast<int32>(Text.size()));
		return FString(Converted.Length(), Converted.Get());
	}
}

// Called by AppsFlyerEngineRpcBridge on the Android main thread.
JNI_METHOD void Java_com_appsflyer_engine_rpc_AppsFlyerEngineRpcBridge_nativeDeliverRpcEvent(
	JNIEnv* Env, jclass, jstring EventJson)
{
	if (!EventJson)
	{
		return;
	}
	const std::string Event = AfToUtf8(FJavaHelper::FStringFromParam(Env, EventJson));
	std::function<void(const std::string&)> Sink;
	{
		FScopeLock Lock(&GAfEventSinkMutex);
		Sink = GAfEventSink;
	}
	if (Sink)
	{
		Sink(Event);
	}
}

FAppsFlyerAndroidTransport::FAppsFlyerAndroidTransport()
{
	JNIEnv* Env = UE::Jni::Env;
	BridgeClass = AndroidJavaEnv::FindJavaClassGlobalRef(AfBridgeClassName);
	if (!BridgeClass)
	{
		AfTakeJavaException(Env);
		UE_LOG(LogAppsFlyerSDK, Error, TEXT("[SDK7] %hs not found; is appsflyer-engine-rpc-bridge.aar packaged?"),
		       AfBridgeClassName);
		return;
	}
	ExecuteRpcBlockingMethod = Env->GetStaticMethodID(BridgeClass, "executeRpcBlocking", "(Ljava/lang/String;)Ljava/lang/String;");
	AttachSinkMethod = Env->GetStaticMethodID(BridgeClass, "attachNativeEventSink", "()V");
	DetachSinkMethod = Env->GetStaticMethodID(BridgeClass, "detachNativeEventSink", "()V");
	if (!ExecuteRpcBlockingMethod || !AttachSinkMethod || !DetachSinkMethod)
	{
		UE_LOG(LogAppsFlyerSDK, Error, TEXT("[SDK7] AppsFlyerEngineRpcBridge method lookup failed: %s"),
		       *AfTakeJavaException(Env));
		Env->DeleteGlobalRef(BridgeClass);
		BridgeClass = nullptr;
	}
}

FAppsFlyerAndroidTransport::~FAppsFlyerAndroidTransport()
{
	setEventSink(nullptr);
	if (BridgeClass)
	{
		JNIEnv* Env = UE::Jni::Env;
		Env->DeleteGlobalRef(BridgeClass);
		BridgeClass = nullptr;
	}
}

AppsFlyerRpc::Platform FAppsFlyerAndroidTransport::platform() const
{
	return AppsFlyerRpc::Platform::Android;
}

bool FAppsFlyerAndroidTransport::executeBlocking(const std::string& requestJson, std::string& responseJson,
                                                 AppsFlyerRpc::RpcError& error)
{
	if (!IsAvailable())
	{
		error = {AppsFlyerRpc::ErrorCode::kTransportError, "AppsFlyer Android bridge is not available"};
		return false;
	}

	// Attaches the RPC worker thread to the JVM on first use; it is detached when the thread exits.
	JNIEnv* Env = UE::Jni::Env;
	auto Request = FJavaHelper::ToJavaString(Env, AfFromUtf8(requestJson));
	jstring Response = static_cast<jstring>(Env->CallStaticObjectMethod(BridgeClass, ExecuteRpcBlockingMethod, *Request));
	const FString Exception = AfTakeJavaException(Env);
	if (!Exception.IsEmpty())
	{
		if (Response)
		{
			Env->DeleteLocalRef(Response);
		}
		error = {AppsFlyerRpc::ErrorCode::kTransportError, AfToUtf8(Exception)};
		return false;
	}
	if (!Response)
	{
		error = {AppsFlyerRpc::ErrorCode::kTransportError, "AppsFlyer Android bridge returned null"};
		return false;
	}
	responseJson = AfToUtf8(FJavaHelper::FStringFromLocalRef(Env, Response));
	return true;
}

void FAppsFlyerAndroidTransport::setEventSink(std::function<void(const std::string& eventJson)> sink)
{
	FScopeLock Lock(&GAfEventSinkMutex);
	GAfEventSink = std::move(sink);
}

void FAppsFlyerAndroidTransport::AttachEventSink()
{
	CallStaticVoid(AttachSinkMethod);
}

void FAppsFlyerAndroidTransport::DetachEventSink()
{
	CallStaticVoid(DetachSinkMethod);
}

void FAppsFlyerAndroidTransport::CallStaticVoid(jmethodID Method) const
{
	if (!IsAvailable())
	{
		return;
	}
	JNIEnv* Env = UE::Jni::Env;
	Env->CallStaticVoidMethod(BridgeClass, Method);
	const FString Exception = AfTakeJavaException(Env);
	if (!Exception.IsEmpty())
	{
		UE_LOG(LogAppsFlyerSDK, Error, TEXT("[SDK7] AppsFlyerEngineRpcBridge call failed: %s"), *Exception);
	}
}

#endif // PLATFORM_ANDROID
