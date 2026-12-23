#include "AfQaConfig.h"

#include "AfQaLog.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

#if PLATFORM_ANDROID
#include "Android/AndroidJavaEnv.h"
#elif PLATFORM_IOS
#import <Foundation/Foundation.h>
#endif

FString AfQaConfig::EnvFilePath()
{
	return FPaths::ProjectContentDir() / TEXT("AfQa/af-qa.env");
}

bool AfQaConfig::IsQaBuild()
{
	return FPaths::FileExists(EnvFilePath());
}

bool AfQaConfig::LoadCredentials(FAfQaCredentials& Out)
{
	FString Raw;
	if (!FFileHelper::LoadFileToString(Raw, *EnvFilePath()))
	{
		AfQaLog::Line(TEXT("CONFIG"), TEXT("DEV_KEY missing - run ./scripts/ue-prepare-qa-env.sh (writes Content/AfQa/af-qa.env from .env or ENV_FILE)"));
		return false;
	}

	TArray<FString> Lines;
	Raw.ParseIntoArrayLines(Lines);
	for (FString Line : Lines)
	{
		Line.TrimStartAndEndInline();
		FString Key, Value;
		if (Line.IsEmpty() || Line.StartsWith(TEXT("#")) || !Line.Split(TEXT("="), &Key, &Value))
		{
			continue;
		}
		Key.TrimStartAndEndInline();
		Value.TrimStartAndEndInline();
		Value.TrimQuotesInline();
		if (Key == TEXT("DEV_KEY"))
		{
			Out.DevKey = Value;
		}
		else if (Key == TEXT("APP_ID"))
		{
			Out.AppId = Value;
		}
	}

	if (Out.DevKey.IsEmpty())
	{
		AfQaLog::Line(TEXT("CONFIG"), TEXT("DEV_KEY missing"));
		return false;
	}
#if PLATFORM_IOS
	if (Out.AppId.IsEmpty())
	{
		AfQaLog::Line(TEXT("CONFIG"), TEXT("APP_ID missing (required on iOS)"));
		return false;
	}
#endif
	return true;
}

FString AfQaConfig::LaunchMode()
{
#if PLATFORM_ANDROID
	JNIEnv* Env = AndroidJavaEnv::GetJavaEnv();
	jobject Activity = AndroidJavaEnv::GetGameActivityThis();
	if (!Env || !Activity)
	{
		return FString();
	}
	FString Mode;
	jclass ActivityClass = Env->GetObjectClass(Activity);
	jmethodID GetIntent = Env->GetMethodID(ActivityClass, "getIntent", "()Landroid/content/Intent;");
	jobject Intent = GetIntent ? Env->CallObjectMethod(Activity, GetIntent) : nullptr;
	if (Intent)
	{
		jclass IntentClass = Env->GetObjectClass(Intent);
		jmethodID GetStringExtra = Env->GetMethodID(IntentClass, "getStringExtra", "(Ljava/lang/String;)Ljava/lang/String;");
		jstring Key = Env->NewStringUTF("afQaMode");
		jstring Value = GetStringExtra ? (jstring)Env->CallObjectMethod(Intent, GetStringExtra, Key) : nullptr;
		if (Value)
		{
			Mode = FJavaHelper::FStringFromLocalRef(Env, Value);
		}
		Env->DeleteLocalRef(Key);
		Env->DeleteLocalRef(IntentClass);
		Env->DeleteLocalRef(Intent);
	}
	Env->DeleteLocalRef(ActivityClass);
	if (Env->ExceptionCheck())
	{
		Env->ExceptionClear();
	}
	return Mode;
#elif PLATFORM_IOS
	NSString* Mode = [[NSUserDefaults standardUserDefaults] stringForKey:@"afQaMode"];
	return Mode.length > 0 ? FString(UTF8_TO_TCHAR(Mode.UTF8String)) : FString();
#else
	return FString();
#endif
}
