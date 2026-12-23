// Demo-owned SDK setup, the way a game does it: listeners, settings, init, then start on each
// session-ready (after the ATT prompt on iOS). The plugin itself never starts the SDK.

#pragma once

#include "CoreMinimal.h"

/** Values the Demo reads from the [AppsFlyerDemo] section of the Engine config. */
struct FDemoAppsFlyerConfig
{
	FString DevKey;
	FString AppleAppId;
};

namespace DemoAppsFlyerStart
{
	/**
	 * [AppsFlyerDemo] in DefaultEngine.ini, overridden per platform by Config/<Platform>/<Platform>Engine.ini
	 * (git-ignored, where the dev key goes). On iOS, appsFlyerDevKeyIOS wins over appsFlyerDevKey when set.
	 */
	FDemoAppsFlyerConfig LoadConfig();

	/** Runs the whole setup. Call once, after engine init (the RPC client must exist). */
	void Register();
	void Unregister();
}
