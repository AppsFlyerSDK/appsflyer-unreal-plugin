# CI for the SDK 7 plugin

The workflows follow the layout of the Cocos2d-x plugin. Builds, tests and devices run on a self-hosted Mac runner with the label `af-unreal`. Jobs that only call the GitHub API run on `ubuntu-latest` (see [Which runner](#which-runner)).

| Workflow | Starts on | Runs | Secrets |
| --- | --- | --- | --- |
| `lint-test-build.yml` | pull requests from this repository to `development`, `master`, `releases/**` and `dev/**` (not for changes to `*.md` and `docs/` only); manual; a call from another workflow (`skip_unit`, `skip_builds`) | version pins, headless C++ tests, Android JVM tests, schema/codegen parity, Unreal editor build and Automation tests | none |
| `android-e2e.yml`, `ios-e2e.yml` | manual (**Actions > Android E2E / iOS E2E > Run workflow**); a call from another workflow | QA Demo package build, then the test plan: Android on a headless emulator the job starts (`target: device` for the USB phone); iOS natively on the runner Mac (`target: device` for the USB iPhone) | `ENV_FILE` in the `e2e` environment |
| `rc-release.yml` | manual | release branch, version bump, Lint, Test & Build, both E2E suites, GitHub prerelease, RC Smoke, release PR | `ENV_FILE` (through E2E), `CI_SLACK_WEBHOOK_URL` |
| `rc-smoke.yml` | a call from `rc-release.yml`; manual (rerun) | the smoke plan on Android and iOS against the prerelease tag, then the check `rc-smoke/github` | `ENV_FILE` (through E2E) |
| `rc-smoke-gate.yml` | pull requests from `releases/**` to `master` | waits for `rc-smoke/github` on the PR head | none |
| `promote-release.yml` | the label `pass QA ready for deploy` on a release PR | strips `-rcN` from every version pin and pushes the commit | `CI_SLACK_WEBHOOK_URL` |
| `production-release.yml` | a merged release PR to `master`; manual | GitHub release `vX.Y.Z` on the merge commit | `CI_SLACK_WEBHOOK_URL` |

E2E inputs:

| Input | Meaning |
| --- | --- |
| `ref` | A branch or tag of this repository. Empty means the branch the workflow runs from. |
| `plan` | `e2e` runs `.af-e2e/test-plan.json`, every phase. `smoke` runs `.af-smoke/rc-test-plan.json`, one fresh-install launch. |
| `run_scenarios` | Off builds the package and stops. |
| `scenario_phase` | Runs one phase only, for example `phase_7`. |

The scripts behind the jobs:
- `verify-version-consistency.sh`: every version pin matches `version/plugin-version.json`.
- `run-core-tests.sh`, `verify-schema-codegen.sh` and `ci-unreal-tests.sh` for the checks.
- `ci-e2e.sh`: builds the package, runs the plan and prints the summary through `ci-e2e-summary.sh`.
- `update-plugin-versions.sh`: sets the plugin and native SDK versions in every pin, regenerates `AppsFlyerPluginMetadata.h`, and for a new iOS version downloads the xcframeworks and updates their checksums. `resolve-android-rpc-from-bom.sh` finds the bridge version a BOM pins.
- `rc-promote-strip-rc.sh`: `X.Y.Z-rcN` to `X.Y.Z`, the RELEASENOTES heading included.
- `render-github-release-notes.sh`: the RELEASENOTES section for a version, used as the GitHub release body.
- `ci-slack-notify.sh`: one Slack message; does nothing when no webhook is set.

Each of them also runs locally.

## Release flow

1. **Cut the RC.** In **Actions > RC Release > Run workflow**, run from `development` (or the branch named in `base_branch`), with the plugin version `X.Y.Z-rcN` and the native SDK versions. Leave `android_rpc_version` empty to take the bridge version the BOM pins.
   - The workflow pushes `releases/X.x.x/X.Y.x/X.Y.Z-rcN` with the version bump commit.
   - It runs Lint, Test & Build and both E2E suites on that branch.
   - Each E2E and smoke job waits for approval by a reviewer of the `e2e` environment: four approvals per RC.
   - `dry_run` (on by default) stops here: the branch stays, but there is no prerelease, smoke, PR or Slack message. `skip_e2e` is allowed only with `dry_run`.
   - Without `dry_run`, it creates the GitHub prerelease `vX.Y.Z-rcN`, runs RC Smoke against that tag, opens the PR `Release X.Y.Z-rcN` to `master` and posts the results to Slack.
2. **QA.** RC Smoke posts the check `rc-smoke/github` on the tag's commit, which is the PR head. When QA approves, add the label `pass QA ready for deploy` to the PR.
3. **Promote.** `promote-release.yml` checks that `rc-smoke/github` passed on the PR head, strips `-rcN` and pushes the commit to the release branch. If someone pushed to the branch after the smoke, it stops: rerun RC Smoke first (**Actions > RC Smoke**, with the RC version and the release branch).
4. **Release.** Merge the PR. `production-release.yml` creates the GitHub release `vX.Y.Z` on the merge commit, with the RELEASENOTES section as the body, and posts to Slack.

Before cutting the RC, add a RELEASENOTES section for the version. If there is none, the bump adds an empty `### X.Y.Z-rcN` heading.

**Differences from the Cocos2d-x flow:**
- RC Smoke is a step of RC Release, not a `workflow_run` trigger. A `workflow_run` event does not carry the inputs of the run that triggered it, so the smoke could not learn the RC version or the `dry_run` flag.
- The check `rc-smoke/github` is posted on the commit of the tag the smoke tested.

**Limits that come from GitHub:**
- **The workflows must be on `master`.** A manual start, and the triggers on pull requests to `master`, use the workflow files from the default branch.
- **The workflow token starts no workflows.** Lint, Test & Build and RC Smoke Gate do not run on the PR that RC Release opens, nor on the promote commit. RC Release has already run both on the same code. RC Smoke Gate runs when a person pushes to the PR, or closes and reopens it.
- **Do not make `rc-smoke/github` a required check.** The promote commit changes the PR head, and the check stays on the commit that was tested, so a required check would block the merge.

## Which runner

There is one self-hosted runner, so the jobs that wait on something run elsewhere:
- **Self-hosted (`af-unreal`):** everything that builds or needs the devices: Lint, Test & Build, E2E, smoke, and the version bump and promote (codegen needs cmake, and a new iOS version needs the xcframework repack).
- **`ubuntu-latest`:** jobs that only call the GitHub API: input checks, gates, release and PR creation, the check run, PR comments and Slack. RC Smoke Gate polls for up to 40 minutes. On the single self-hosted runner it would hold the runner, and the smoke it waits for could never start. These jobs get no `ENV_FILE` and do not touch the devices.

If the organization does not allow GitHub-hosted runners, the API jobs can move to `af-unreal`, except RC Smoke Gate: drop it, because `promote-release.yml` checks `rc-smoke/github` itself.

## Security model

The repository is public, so anyone can read the CI logs, and anyone can open a pull request.

- **No code from forks runs on the runner.** Every job in `lint-test-build.yml` skips pull requests from forks. E2E starts only by hand or from another workflow.
- **E2E tests only code from this repository.** `ref` must be a branch or tag of this repository. Commit SHAs and `refs/pull/...` are refused, so a fork's commit cannot reach the dev key.
- **The dev key lives only in the `e2e` environment.** A job that uses it waits for a reviewer's approval.
  - The key reaches only the steps that need it, and the bare key is masked in the log.
  - `ci-e2e.sh` unsets it after the package build, so the test run never sees it.
- **Device data stays on the runner.** E2E logs and reports contain device identifiers (GAID, AppsFlyer UID, serial number). They are written to `AF_E2E_ARCHIVE` on the runner and never uploaded. The CI log and the job summary show only pass/fail per check.
- **No secrets are left on disk.** After each E2E job, whatever the result, `Content/AfQa/af-qa.env` and the built package (which contains the key) are deleted.
- **The token is read-only.** Workflows get `contents: read`. Each job that writes asks for its own permission: `contents: write` to push the release branch or create a release, `pull-requests: write` for the PR and comments, and `checks: write` for `rc-smoke/github`.
  - Checkout keeps git credentials only in the two jobs that push: the bump in RC Release and the promote. Elsewhere it uses `persist-credentials: false`.
  - `actions/checkout` and `actions/github-script` are pinned to a commit. There are no other third-party actions: Slack goes through `curl`.
- **The release jobs act only on this repository's branches.** Promote and production release skip pull requests from forks and act only on `releases/**` branches. Promote pushes only if the branch head is the commit the smoke tested.
- **The Slack webhook is a secret.** `ci-slack-notify.sh` reads it from the environment and never prints it. Without it the step does nothing.
- **Inputs are not pasted into scripts.** Workflow inputs reach the scripts as environment variables and are checked there.
- **No artifact uploads.** Nothing from the runner is published.

## Runner setup

On the Mac that has UE 5.7, Xcode and the Android SDK:

1. **Register the runner.** In **Settings > Actions > Runners > New self-hosted runner**, register it for this repository only, not for the organization, and add the label `af-unreal`. Use runner version 2.327.1 or later (`actions/checkout` v6 runs on Node 24).
2. **Start it in a logged-in session.** Run `./run.sh` from Terminal, not as a launchd daemon. iOS code signing needs the login keychain, and `devicectl` needs the user session. Do not run the runner as root.
3. **Set its environment.** Put a `.env` file in the runner folder. The runner reads it at start.
   ```
   UE_ROOT=/Users/Shared/Epic Games/UE_5.7
   ANDROID_HOME=/Users/<user>/Library/Android/sdk
   JAVA_HOME=<JDK 17 or later>
   XCODE_BUILD=/Applications/Xcode_26.4.app
   XCODE_DEVICE=/Applications/Xcode_27.app
   AF_E2E_ARCHIVE=/Users/<user>/af-e2e-runs
   ```
   This file holds paths only. Never put the dev key here.
4. **Prepare the devices for E2E.**
   - Android runs on an emulator by default. Install the emulator and the image once: `sdkmanager emulator "system-images;android-35;google_apis_playstore;arm64-v8a"`. The first run creates the AVD `af-unreal-e2e` from it. Each run boots it headless on port 5584 (`emulator-5584`) with wiped data, so the app installs fresh, and shuts it down at the end. It renders on the Mac GPU (`-gpu host`, still without a window): on SwiftShader, Unreal hangs in Vulkan RHI init. A phone connected at the same time is not touched. Override with `AF_E2E_AVD`, `AF_E2E_AVD_IMAGE`, `AF_E2E_EMULATOR_PORT` and `AF_E2E_EMULATOR_GPU` in the runner `.env`.
   - For `target: device`, connect the Android phone with USB debugging authorised. The job keeps it awake during the run.
   - For iOS `target: device`, connect the iPhone and unlock it. Turn off auto-lock (**Settings > Display & Brightness > Auto-Lock > Never**): a locked phone fails the run.
   - iOS runs on the runner Mac by default (`target: mac`), no phone is needed. The job wraps the same arm64 build as an iOS app for an Apple silicon Mac ("Designed for iPad", `MakeMacNative.sh`, what BuildCookRun `-macnative` does) and runs it on the runner Mac. The runner Mac must be in the provisioning profile, like a test device. For a fresh install the runner deletes the app's data container, and macOS allows that only with Full Disk Access: in **System Settings > Privacy & Security > Full Disk Access**, turn it on for the app that starts the runner (Terminal, when `./run.sh` runs in Terminal). The Demo turns off the engine plugin `OnlineSubsystemIOS`: its MarketplaceKit check crashes an iOS app on a Mac, and the Demo does not use it.

## Repository settings

A repository admin sets these once:

1. **Approval for fork PRs.** In **Settings > Actions > General > Fork pull request workflows**, select "Require approval for all external contributors".
2. **Token permissions.** In **Settings > Actions > General > Workflow permissions**, select "Read repository contents and packages permissions".
3. **The `e2e` environment.** In **Settings > Environments > New environment**, create `e2e`:
   - **Required reviewers:** the people who may start E2E.
   - **Deployment branches and tags:** selected branches, namely `development`, `master`, `releases/**` and `dev/**`.
   - **Environment secret `ENV_FILE`:** the text of a `.env` file (see `.af-e2e/env.example`):
     ```
     DEV_KEY=<dev key of the QA app>
     APP_ID=<Apple App ID, digits>
     ```
   Do not add `ENV_FILE` as a repository secret: then any workflow could read it without approval.
4. **PR creation by workflows.** In **Settings > Actions > General > Workflow permissions**, select "Allow GitHub Actions to create and approve pull requests". RC Release needs it to open the release PR.
5. **The label.** Create the label `pass QA ready for deploy` (**Issues > Labels > New label**).
6. **Slack.** In **Settings > Secrets and variables > Actions**, add the repository secret `CI_SLACK_WEBHOOK_URL`: an incoming webhook for the release channel.

Use the dev key of a QA app, not of a production app.

## Where to find results

- **Lint, Test & Build:** the job log shows each check and one line per Automation test. The full build and test logs stay in the runner's temp folder for that job.
- **E2E:**
  - The job summary has a table of each phase and check, with its status.
  - Everything else is on the runner in `$AF_E2E_ARCHIVE/<run id>-<attempt>-<platform>/`: `runner-output.txt`, the report JSON, phase logs, `ue-build-e2e.txt` and `BuildCookRun-e2e.log`. Do not attach these files to issues or MRs as they are: they contain device identifiers.
