// QA log lines for the E2E runner (scripts/af-scenario-runner.sh).
//
// Every line reads "[AF_QA][<tag>] <message>". It goes to the UE log, to the platform log
// (logcat tag AF_QA, NSLog on iOS) and to af_qa_logs.txt in the app's private storage:
//   Android: <internal files dir>/af_qa_logs.txt   (adb shell run-as <pkg> cat files/af_qa_logs.txt)
//   iOS:     <Documents>/af_qa_logs.txt
// The runner matches these strings, so keep them in step with .af-e2e/test-plan.json.
// The file grows across launches on purpose: phases without a fresh install check lines from
// earlier launches (a deep-link relaunch still needs the first launch's is_first_launch=true).
// Uninstalling the app clears it.

#pragma once

#include "CoreMinimal.h"

DECLARE_LOG_CATEGORY_EXTERN(LogAfQa, Log, All);

namespace AfQaLog
{
	void Line(const FString& Tag, const FString& Message);

	/** "[AF_QA][CALLBACK][<Name>] <Message>" */
	void Callback(const FString& Name, const FString& Message);
}
