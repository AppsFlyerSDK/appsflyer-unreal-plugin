# CI for the SDK 7 plugin

Two workflows run on a self-hosted Mac runner with the label `af-unreal`.

| Workflow | Starts on | Runs | Secrets |
| --- | --- | --- | --- |
| `sdk7-checks.yml` | push to `development`, `master`, `dev/**`; pull requests from this repository; manual | RPC core tests, schema/codegen parity, Android bridge JVM tests, editor build, Automation tests | none |
| `sdk7-e2e.yml` | manual only (**Actions > SDK 7 E2E > Run workflow**) | QA Demo package build, `.af-e2e/test-plan.json` on the connected devices | `ENV_FILE` in the `e2e` environment |

## Security model

The repository is public, so anyone can read the CI logs, and anyone can open a pull request.

- **No code from forks runs on the runner.** `sdk7-checks.yml` skips pull requests from forks, and `sdk7-e2e.yml` starts only by hand.
- **The dev key lives only in the `e2e` environment.** A job that uses it waits for a reviewer's approval. It goes only to the steps that need it, and the bare key is masked in the log.
- **Device data stays on the runner.** E2E logs and reports contain device identifiers (GAID, AppsFlyer UID, serial number). They are written to `AF_E2E_ARCHIVE` on the runner and never uploaded. The CI log and the job summary show only pass/fail per check.
- **No secrets are left on disk.** After each E2E job, `Content/AfQa/af-qa.env` and the built package (which contains the key) are deleted.
- **The token is read-only.** Workflows get `contents: read`. Checkout does not keep the token in `.git/config` (`persist-credentials: false`). `actions/checkout` is pinned to a commit.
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
   - Connect the Android phone with USB debugging authorised. The workflow keeps it awake during the run.
   - Connect the iPhone and unlock it. Turn off auto-lock (**Settings > Display & Brightness > Auto-Lock > Never**): a locked phone fails the run.

## Repository settings

A repository admin sets these once:

1. **Approval for fork PRs.** In **Settings > Actions > General > Fork pull request workflows**, select "Require approval for all external contributors".
2. **Token permissions.** In **Settings > Actions > General > Workflow permissions**, select "Read repository contents and packages permissions".
3. **The `e2e` environment.** In **Settings > Environments > New environment**, create `e2e`:
   - **Required reviewers:** the people who may start E2E.
   - **Deployment branches and tags:** selected branches, namely `development`, `master` and `dev/**`.
   - **Environment secret `ENV_FILE`:** the text of a `.env` file (see `.af-e2e/env.example`):
     ```
     DEV_KEY=<dev key of the QA app>
     APP_ID=<Apple App ID, digits>
     ```
   Do not add `ENV_FILE` as a repository secret: then any workflow could read it without approval.

Use the dev key of a QA app, not of a production app.

## Where to find results

- **Checks:** the job log shows each step and one line per Automation test. The full build and test logs stay in the runner's temp folder for that job.
- **E2E:**
  - The job summary has a table of each phase and check, with its status.
  - Everything else is on the runner in `$AF_E2E_ARCHIVE/<run id>-<attempt>-<platform>/`: `runner-output.txt`, the report JSON, phase logs, `ue-build-e2e.txt` and `BuildCookRun-e2e.log`. Do not attach these files to issues or MRs as they are: they contain device identifiers.
