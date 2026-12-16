// QA auto-run: calls the SDK 7 API in a fixed order and logs each result as an [AF_QA] line,
// so scripts/af-scenario-runner.sh can check a build without anyone tapping the tiles.
// Same flow and log strings as the Cocos2d-x plugin's AfQaAutoRun (E2E-001..E2E-006):
//
//   register deep-link + conversion listeners
//   enableDebug, setCustomerUserId, setCurrencyCode, setAdditionalData, setConsentData
//   init -> session ready -> start(awaitResponse)
//   getSdkVersion, getAppsFlyerUID
//   events: qa_demo_launch, af_purchase, af_content_view, qa_custom_purchase (nested), qa_identity_check
//   logAdRevenue
//   stop(true) -> qa_suppressed -> stop(false) -> qa_resumed
//   "--- Auto run complete ---"
//
// No ATT prompt in QA mode: the run has to finish without a tap.
// iOS: a "-deepLinkURL <url>" launch argument is passed to the SDK as an openURL (E2E-002/003).

#pragma once

namespace AfQaAutoRun
{
	/** Call once after engine init, when AfQaConfig::IsQaBuild() is true. */
	void Start();
}
