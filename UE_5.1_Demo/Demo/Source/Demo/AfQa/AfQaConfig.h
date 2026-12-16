// QA mode switch and credentials.
//
// The Demo runs the QA auto-run instead of its normal start when the build ships
// Content/AfQa/af-qa.env (DEV_KEY=..., APP_ID=...). scripts/ue-prepare-qa-env.sh writes it from
// the repo .env or the ENV_FILE secret; it is gitignored and staged as a loose (NonUFS) file.

#pragma once

#include "CoreMinimal.h"

struct FAfQaCredentials
{
	FString DevKey;
	FString AppId;
};

namespace AfQaConfig
{
	/** Path of af-qa.env inside the packaged build. */
	FString EnvFilePath();

	/** True when af-qa.env is in the build: the Demo runs the QA auto-run. */
	bool IsQaBuild();

	/** Reads af-qa.env. Logs [AF_QA][CONFIG] and returns false when DEV_KEY is missing. */
	bool LoadCredentials(FAfQaCredentials& Out);

	/**
	 * Auto-run mode set by the E2E runner for one phase, empty by default: the intent extra
	 * "afQaMode" on Android (am start --es afQaMode <mode>), the launch argument "-afQaMode <mode>" on iOS.
	 */
	FString LaunchMode();
}
