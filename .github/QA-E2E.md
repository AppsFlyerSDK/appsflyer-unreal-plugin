# Demo QA auto-run and E2E runner

The Demo project (`UE_5.1_Demo/Demo`) has a QA mode that calls the SDK 7 API in a fixed order without any taps, and prints each result as an `[AF_QA]` line. `scripts/af-scenario-runner.sh` installs the build, launches it, sends deep links, collects those lines and checks them against [`.af-e2e/test-plan.json`](../.af-e2e/test-plan.json). The runner and the plan come from the Cocos2d-x plugin, with the same log contract, so a single pipeline step can drive both plugins.

## What the auto-run covers

`Source/Demo/AfQa/AfQaAutoRun.cpp` makes these calls, in this order:

1. `registerDeepLinkListener` and `registerConversionListener`.
2. Before start: `enableDebug`, `setCustomerUserId`, `setCurrencyCode`, `setAdditionalData` and `setConsentData`.
3. `init`, then `start(awaitResponse)` on session ready.
4. `getSdkVersion` and `getAppsFlyerUID`.
5. Events: `qa_demo_launch`, `af_purchase`, `af_content_view`, `qa_custom_purchase` and `qa_identity_check`. `qa_custom_purchase` carries a number and a nested map through `EventValuesJson`.
6. `logAdRevenue`.
7. `stop(true)`, `qa_suppressed`, `stop(false)` and `qa_resumed`.
8. Worker lane probe (P2-10), in `[AF_QA][lanes]` lines:
   - `getAppsFlyerUID` timed 5 times;
   - `logEvent` with `awaitResponse=true` and `validateAndLogInAppPurchase`, each on its own and with `getAppsFlyerUID` sent right behind it (`blocked=yes` when the fast call waited for the slow one);
   - the longest frame while the probe ran (`max_frame_ms`).

   The purchase is made up, so the server answers 401. `no_fatal_errors` skips it through `ignore_http_urls`.
9. The run ends with `[AF_QA][AUTO_APIS] --- Auto run complete ---`.

QA mode does not show the ATT prompt.

| Plan phase | Scenario | Fresh install |
| --- | --- | --- |
| `phase_1` | Cold launch: every step above, `is_first_launch=true`, no errors. | yes |
| `phase_2` | Background deep link `demo://deeplink?deep_link_value=qa_deeplink_bg…` gives `status=FOUND` exactly once. On Android the Launch carries the link. | no |
| `phase_3` | Deep link (`qa_deeplink_fg`) after a fresh install and 2 s on the launcher: `status=FOUND` exactly once. On Android the Launch carries the link. | yes |
| `phase_3b` | Android only. A link (`qa_deeplink_front`) opened while the app stays in front: the intent reaches the running app, and no `onDeepLinking` fires, as in the native SDK. | no |
| `phase_3c` | Android only. Home, then the launcher icon: the link from `phase_3b` fires `onDeepLinking` exactly once, late, and the Launch carries it. | no |
| `phase_4` | Custom event with a number and a nested map. | no |
| `phase_5` | Identity: customer user id, currency and additional data. | yes |
| `phase_6` | `stop` toggle. On Android, SDK logcat must show the stop cycle, and no request body may name `qa_suppressed`, also after `stop(false)`. | no |
| `phase_7` | Manual deferred deep linking, launched with the QA mode `ddl_manual`: `disableAutomaticDeferredDeepLink` before `init`, no `onDeepLinking` in the 8 s after `start`, then `performDeferredDeepLinking` and `onDeepLinking` (`NOT_FOUND` for an organic install). On Android, SDK logcat must show the request held and then sent. | yes |

## Credentials and the QA switch

The Demo runs in QA mode when the package contains `Content/AfQa/af-qa.env`, which holds `DEV_KEY=` and `APP_ID=`. `scripts/ue-prepare-qa-env.sh` writes that file:

- from the `ENV_FILE` environment variable in CI (a secret holding the whole file);
- otherwise from the repo `.env` (start from `.af-e2e/env.example`).

`.env` and `Content/AfQa/` are gitignored. `DefaultGame.ini` stages `AfQa` as a loose file.

Without `af-qa.env` the Demo behaves as usual: ATT, then start, then the tiles. To remove the file, run `scripts/ue-prepare-qa-env.sh --clean`.

## Logs

`AfQaLog` writes each line to:

- the UE log;
- logcat, under the tag `AF_QA`;
- NSLog on iOS;
- `af_qa_logs.txt` in the app's private storage:
  - Android: the internal `files/` directory, read by the runner with `adb shell run-as`;
  - iOS: `Documents/`, read by the runner from the simulator container or with `devicectl device copy from`.

## Run locally

Prerequisites: `jq`, UE 5.7 and a connected device. For iOS, also Xcode 26.4 to build.

```bash
cp .af-e2e/env.example .env        # fill in DEV_KEY and APP_ID

# Android (a device or emulator under adb; the APK carries its data, no OBB)
./scripts/ue-build-e2e.sh android
./scripts/af-scenario-runner.sh --platform android --plan .af-e2e/test-plan.json

# Android build and run on a fresh headless emulator, as CI does (ANDROID_TARGET=device for a phone)
RUN_DIR=/tmp/af-e2e-android ./scripts/ci-e2e.sh android

# iOS build run natively on this Apple silicon Mac, no iPhone (needs Full Disk Access for the terminal)
RUN_DIR=/tmp/af-e2e-ios ./scripts/ci-e2e.sh ios

# iOS on a physical iPhone (unlocked, trusted)
./scripts/ue-build-e2e.sh ios
XCODE_DEVICE=/Applications/Xcode_27.app ./scripts/af-scenario-runner.sh --platform ios --ios-device auto --plan .af-e2e/test-plan.json
```

Add `--phase phase_2` to run one phase. Reports are written to `.af-e2e/reports/` (gitignored), with one log file per phase.

For a quick check, use the smoke plan instead: `--plan .af-smoke/rc-test-plan.json`. It runs one fresh-install launch with the main checks of `phase_1`. Its reports go to `.af-smoke/reports/` (gitignored).

## Notes

- **iOS deep-link phases.** These phases launch the app with `-deepLinkURL <url>`. The QA auto-run passes that URL to the SDK as an `openURL`, which is the same path as a real custom-scheme open.
- **Android deep links.** The Demo's activity has an intent filter for the scheme `demo` with host `deeplink`.
- **iOS HTTP checks.** iOS has no HTTP status lines to read, so the plan counts the `[AF_QA] … result: SUCCESS` lines of awaited events instead. The same applies on a simulator and on a device.
- **Phase 6 can warn on Android.** This is a real SDK finding (DELIVERY-139540): Android SDK 7.0.4 and 7.1.0 sometimes send an event logged while stopped once `stop(false)` follows within a few milliseconds. The SDK creates the queue task late and reads the stopped flag only when the task runs. Until the SDK is fixed, `suppressed_event_not_sent` has `"fail_action": "warn"`: it is reported as a warning and does not fail the run. Set it back to `fail` once the fix ships. Run `phase_6` together with the phases before it: on its own it sees no SDK logcat, and the `sdk_stop_cycle_in_logcat` guard fails it on purpose instead of letting an empty log pass.
- **Local config.** A QA build runs only the QA auto-run, not the Demo's own setup (`DemoAppsFlyerStart`), and the plugin starts nothing by itself. A local `Config/<Platform>/<Platform>Engine.ini` with a dev key therefore does not affect the run.
- **QA modes.** A phase can set `launch_mode`. The runner passes it as the intent extra `afQaMode` on Android (`am start --es afQaMode <mode>`) and as the launch argument `-afQaMode <mode>` on iOS. The Demo reads it in `AfQaConfig::LaunchMode()`.
