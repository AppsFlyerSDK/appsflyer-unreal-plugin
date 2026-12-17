# CI for the SDK 7 plugin

The workflows follow the layout of the Cocos2d-x plugin. They run on a self-hosted Mac runner with the label `af-unreal`.

| Workflow | Starts on | Runs | Secrets |
| --- | --- | --- | --- |
| `lint-test-build.yml` | pull requests from this repository to `development`, `master`, `releases/**` and `dev/**` (not for changes to `*.md` and `docs/` only); manual; a call from another workflow (`skip_unit`, `skip_builds`) | version pins, headless C++ tests, Android JVM tests, schema/codegen parity, Unreal editor build and Automation tests | none |
| `android-e2e.yml`, `ios-e2e.yml` | manual (**Actions > Android E2E / iOS E2E > Run workflow**); a call from another workflow | QA Demo package build, then the test plan on the connected device | `ENV_FILE` in the `e2e` environment |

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

Each of them also runs locally.

## Security model

The repository is public, so anyone can read the CI logs, and anyone can open a pull request.

- **No code from forks runs on the runner.** Every job in `lint-test-build.yml` skips pull requests from forks. E2E starts only by hand or from another workflow.
- **E2E tests only code from this repository.** `ref` must be a branch or tag of this repository. Commit SHAs and `refs/pull/...` are refused, so a fork's commit cannot reach the dev key.
- **The dev key lives only in the `e2e` environment.** A job that uses it waits for a reviewer's approval.
  - The key reaches only the steps that need it, and the bare key is masked in the log.
  - `ci-e2e.sh` unsets it after the package build, so the test run never sees it.
- **Device data stays on the runner.** E2E logs and reports contain device identifiers (GAID, AppsFlyer UID, serial number). They are written to `AF_E2E_ARCHIVE` on the runner and never uploaded. The CI log and the job summary show only pass/fail per check.
- **No secrets are left on disk.** After each E2E job, whatever the result, `Content/AfQa/af-qa.env` and the built package (which contains the key) are deleted.
- **The token is read-only.** Workflows get `contents: read`. Checkout does not keep the token in `.git/config` (`persist-credentials: false`). `actions/checkout` is pinned to a commit.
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
   - Connect the Android phone with USB debugging authorised. The job keeps it awake during the run.
   - Connect the iPhone and unlock it. Turn off auto-lock (**Settings > Display & Brightness > Auto-Lock > Never**): a locked phone fails the run.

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

Use the dev key of a QA app, not of a production app.

## Where to find results

- **Lint, Test & Build:** the job log shows each check and one line per Automation test. The full build and test logs stay in the runner's temp folder for that job.
- **E2E:**
  - The job summary has a table of each phase and check, with its status.
  - Everything else is on the runner in `$AF_E2E_ARCHIVE/<run id>-<attempt>-<platform>/`: `runner-output.txt`, the report JSON, phase logs, `ue-build-e2e.txt` and `BuildCookRun-e2e.log`. Do not attach these files to issues or MRs as they are: they contain device identifiers.
