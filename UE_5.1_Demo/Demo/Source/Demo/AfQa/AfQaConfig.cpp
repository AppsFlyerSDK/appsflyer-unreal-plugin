#include "AfQaConfig.h"

#include "AfQaLog.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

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
