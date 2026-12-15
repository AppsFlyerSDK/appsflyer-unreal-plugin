// Demo-owned SDK start: the plugin's auto-init runs with bEnableAutoStart=False, and the Demo
// calls start itself once the ATT prompt (iOS) has been answered.

#pragma once

#include "CoreMinimal.h"

namespace DemoAppsFlyerStart
{
	/** Replaces the auto-init session-ready listener. Call once, after engine init (the RPC client must exist). */
	void Register();
	void Unregister();
}
