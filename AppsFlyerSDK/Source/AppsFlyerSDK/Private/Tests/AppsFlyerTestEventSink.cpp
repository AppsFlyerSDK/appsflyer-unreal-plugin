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
