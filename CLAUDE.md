# AppsFlyer Unreal Plugin AI Workflow

## Project overview

Unreal Engine 4/5 plugin that exposes the AppsFlyer mobile SDK to Blueprint and C++ on Android and iOS.

- Shipped plugin (customers copy this folder into `<Project>/Plugins/`): `AppsFlyerSDK/`
  - `AppsFlyerSDK.uplugin`: descriptor; `VersionName` is the plugin version reported to AppsFlyer.
  - `Source/AppsFlyerSDK/Public/AppsFlyerSDKBlueprint.h`: the public API (`UAppsFlyerSDKBlueprint`, static `UFUNCTION`s, plus the `EAF*` enums and `FAF*` structs).
  - `Source/AppsFlyerSDK/Public/AppsFlyerSDKCallbacks.h`: `UAppsFlyerSDKCallbacks` actor component with the conversion, deep-link and purchase-validation delegates.
  - `Source/AppsFlyerSDK/Public/AppsFlyerSDKSettings.h`: Project Settings → Plugins → AppsFlyer SDK (dev key, Apple App ID, debug, auto-start, TCF, SKAN, App Set ID).
  - `Source/AppsFlyerSDK/Private/AppsFlyerSDKBlueprint.cpp`: all platform logic (`#if PLATFORM_ANDROID` JNI / `#elif PLATFORM_IOS` Objective-C++).
  - `Source/AppsFlyerSDK/AppsFlyer_UPL_Android.xml`: Java methods injected into the Android `GameActivity` and the Gradle dependency on `af-android-sdk`.
  - `Source/AppsFlyerSDK/AppsFlyerSDK.Build.cs` and `Source/ThirdParty/iOS/AppsFlyerLib.embeddedframework.zip`: iOS framework, system frameworks and Swift runtime linking.
- Demo project: `UE_5.1_Demo/Demo` (its `Plugins/AppsFlyerSDK` is a symlink to `AppsFlyerSDK/`).
- Public docs: `README.md`, `RELEASENOTES.md`, `docs/` (synced to readme.io on pushes to `master`).
- There are no automated tests and no CI build; verify changes by building the demo for Android and iOS and running on a device.
- Open PR #57 (SDK 7 RPC migration, Phase 1) adds a schema-generated RPC layer. Refresh `internal-docs/features/` when it lands.

## AI delivery workflow

The feature delivery workflow (Alice PM → Bob/Erin → Dave) is described in `.claude/WORKFLOW.md`.

### Starting a feature

To start the full feature delivery workflow, use the slash command:

```
/af-ship <short description>
```

Variants: `/af-ship-from-prd <notion-url-or-path>` and `/af-ship-from-tech-design <notion-url-or-path>`. `/af-quiz-me` builds a quiz from a tech design and the feature catalog.

This invokes Alice, who writes a PRD, coordinates Bob and Erin if needed, and
manages Dave through tech design, implementation, and feature documentation.
Nothing else triggers the full workflow — all other requests go directly to the
relevant skill.

### Direct invocation

For everything outside of feature delivery, invoke skills directly:

| Task | Invoke |
|------|--------|
| Code question, architecture, implementation | `dave-unreal-engineer` |
| Maintenance task (see list below) | `dave-unreal-engineer` |
| Platform API research, version behavior | `bob-unreal-researcher` |
| Payload analysis, field mapping, schema review | `erin-unreal-analyst` |

### Feature catalog

`internal-docs/features/` holds one `F-NNN-<slug>.md` per public capability (Blueprint/C++ API, callbacks, settings, Android UPL/JNI layer, iOS layer, build and packaging), with call chains verified against the code on `development`. Start from `internal-docs/features/INDEX.md` and `internal-docs/features/DIAGRAM.md`; new docs follow `internal-docs/features/TEMPLATE.md`. Regenerate or extend with `.claude/prompts/generate-feature-catalog.md`. The issue-case bank (`internal-docs/issue-cases/`) has not been generated yet — `.claude/prompts/generate-issue-cases.md` builds it.

## Maintenance bypass

The following do not require a PRD or Alice review — invoke Dave directly:

- Version bumps that touch only the version surfaces: `.uplugin` `VersionName`, the `af-android-sdk` version in `AppsFlyer_UPL_Android.xml`, the iOS `AppsFlyerLib.embeddedframework.zip`, `README.md` and `RELEASENOTES.md`, with no public Blueprint/C++ API change
- `RELEASENOTES.md` and `README.md` updates
- Doc-only edits in `docs/` (synced to readme.io on `master`) or `internal-docs/`
- Demo project changes under `UE_5.1_Demo/` that do not change the plugin
- `.github/` issue-bot / readme-sync workflow and issue-template updates
- Formatting, comment cleanup, typo fixes and dead-code removal (e.g. the unused `afStartLaunch`) with no public API or behavior change

## Output contract

Every `/af-ship` deliverable must include:

- Alice PRD (`internal-docs/prds/`)
- Bob findings (if invoked, `internal-docs/researches/`)
- Erin payload impact (if invoked, `internal-docs/payloads/`)
- Dave tech design (`internal-docs/tech-designs/`)
- Dave implementation + tests (this repo has no test harness yet: at minimum, Android and iOS builds of `UE_5.1_Demo` and a recorded device check; add automated tests where the change makes them possible)
- Dave feature doc (`internal-docs/features/`)
- Alice sign-off at each phase
