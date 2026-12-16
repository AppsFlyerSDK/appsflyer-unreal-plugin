#include "Tests/AppsFlyerTestEventSink.h"

void UAppsFlyerTestEventSink::OnConversion(const FAppsFlyerConversionData& Data)
{
	bAllOnGameThread &= IsInGameThread();
	Conversions.Add(Data);
}

void UAppsFlyerTestEventSink::OnConversionFailure(const FString& Error)
{
	bAllOnGameThread &= IsInGameThread();
	Failures.Add(Error);
}

void UAppsFlyerTestEventSink::OnDeepLink(const FAppsFlyerDeepLinkResult& Result)
{
	bAllOnGameThread &= IsInGameThread();
	DeepLinks.Add(Result);
}

void UAppsFlyerTestEventSink::OnAsyncSuccess(const FAppsFlyerResult& Result)
{
	bAllOnGameThread &= IsInGameThread();
	AsyncSuccesses.Add(Result);
}

void UAppsFlyerTestEventSink::OnAsyncFailure(const FAppsFlyerResult& Result)
{
	bAllOnGameThread &= IsInGameThread();
	AsyncFailures.Add(Result);
}

void UAppsFlyerTestEventSink::OnAsyncStringSuccess(const FString& Value, const FAppsFlyerStringResult& Result)
{
	bAllOnGameThread &= IsInGameThread();
	AsyncStringValues.Add(Value);
	AsyncStringSuccesses.Add(Result);
}

void UAppsFlyerTestEventSink::OnAsyncStringFailure(const FString& Value, const FAppsFlyerStringResult& Result)
{
	bAllOnGameThread &= IsInGameThread();
	AsyncStringValues.Add(Value);
	AsyncStringFailures.Add(Result);
}
