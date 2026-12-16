#include "Tests/AppsFlyerTestEventSink.h"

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
