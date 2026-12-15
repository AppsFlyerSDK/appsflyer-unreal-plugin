#include "AfQaLog.h"

#include "HAL/PlatformMisc.h"
#include "Misc/ScopeLock.h"

#include <stdio.h>

#if PLATFORM_ANDROID
#include <android/log.h>
// Set by the Android launch code to the app's internal files dir (/data/user/0/<pkg>/files).
// Not exported, so this only links in a monolithic build, which Android game builds are.
extern FString GInternalFilePath;
#elif PLATFORM_IOS
#import <Foundation/Foundation.h>
#endif

DEFINE_LOG_CATEGORY(LogAfQa);

namespace
{
	FCriticalSection GFileLock;

	FString LogFilePath()
	{
#if PLATFORM_ANDROID
		return GInternalFilePath / TEXT("af_qa_logs.txt");
#elif PLATFORM_IOS
		NSArray* Dirs = NSSearchPathForDirectoriesInDomains(NSDocumentDirectory, NSUserDomainMask, YES);
		return FString(UTF8_TO_TCHAR([[Dirs firstObject] UTF8String])) / TEXT("af_qa_logs.txt");
#else
		return FString();
#endif
	}

	// Plain stdio: the path is an absolute device path, outside what IPlatformFile maps.
	void AppendFile(const FString& Text)
	{
		const FString Path = LogFilePath();
		if (Path.IsEmpty())
		{
			return;
		}
		FScopeLock Lock(&GFileLock);
		if (FILE* File = fopen(TCHAR_TO_UTF8(*Path), "a"))
		{
			fputs(TCHAR_TO_UTF8(*Text), File);
			fclose(File);
		}
	}
}

void AfQaLog::Line(const FString& Tag, const FString& Message)
{
	const FString Text = FString::Printf(TEXT("[AF_QA][%s] %s"), *Tag, *Message);
	UE_LOG(LogAfQa, Display, TEXT("%s"), *Text);
#if PLATFORM_ANDROID
	__android_log_print(ANDROID_LOG_INFO, "AF_QA", "%s", TCHAR_TO_UTF8(*Text));
#elif PLATFORM_IOS
	NSLog(@"%s", TCHAR_TO_UTF8(*Text));
#endif
	AppendFile(Text + TEXT("\n"));
}

void AfQaLog::Callback(const FString& Name, const FString& Message)
{
	Line(FString::Printf(TEXT("CALLBACK][%s"), *Name), Message);
}
