// Delivers listener events to UAppsFlyerSDKCallbacks components. Game thread only.
//
// An event that arrives while no component is in play (conversion data on a cold start often
// comes before the first level) is held and given to the first component that begins play,
// then dropped, so no event is lost and none is delivered twice.

#pragma once

#include "CoreMinimal.h"

struct FAppsFlyerCallbackPayload;
class UAppsFlyerSDKCallbacks;

namespace AppsFlyerCallbacksRouter
{
	void OnConversionDataSuccess(const FAppsFlyerCallbackPayload& Payload);
	void OnConversionDataFail(const FAppsFlyerCallbackPayload& Payload);
	void OnDeepLinking(const FAppsFlyerCallbackPayload& Payload);

	/** Called by a component in BeginPlay: hands it the held events on the next tick. */
	void OnComponentBeganPlay(UAppsFlyerSDKCallbacks& Component);

	/** Number of held events. For tests. */
	int32 NumPending();
	/** Drops held events. For tests. */
	void Reset();
}
