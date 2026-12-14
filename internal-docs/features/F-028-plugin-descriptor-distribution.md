---
id: F-028
name: Plugin Descriptor, Versioning and Distribution
type: buildAndPackaging
platform: both
status: active
last_verified: 2026-12-14
depends_on: []
---

## Business Purpose
Defines the plugin to the engine (module, loading phase, platforms), carries the version reported to AppsFlyer, and is the unit customers install.

> TODO: enrich from product specs — provide a Notion database URL and re-run Phase 4 to fill this automatically.

---

## Trigger
Engine plugin discovery at editor/game start; release time (version bump).

---

## Call Chain
Paths in brackets are relative to `AppsFlyerSDK/Source/AppsFlyerSDK/`; `file:symbol` names the function.

```
AppsFlyerSDK/AppsFlyerSDK.uplugin
  VersionName "6.18.0", Modules[{ AppsFlyerSDK, Runtime, LoadingPhase Default }]
  EnabledByDefault false, Installed true, RequiresBuildPlatform true, "WhitelistPlatforms": ["IOS"]
Customer install (docs/Installation.md): copy AppsFlyerSDK/ into <Project>/Plugins/ and enable it
Version surfaces bumped together: .uplugin VersionName, UPL af-android-sdk version, iOS framework zip, README.md "vX.Y.Z", RELEASENOTES.md
```

---

## Files
| File | Role |
|------|------|
| `AppsFlyerSDK/AppsFlyerSDK.uplugin` | Descriptor |
| `AppsFlyerSDK/Config/FilterPlugin.ini` | Packaging filter (empty `[FilterPlugin]`) |
| `README.md` | Version line |
| `RELEASENOTES.md` | Release history |
| `docs/Installation.md` | Install steps |

---

## Input / Output
| | |
|--|--|
| **Input** | n/a |
| **Output** | Plugin loaded by the engine; version string for F-006. |

---

## Tests
No automated tests exist in this repository and there is no CI build.

---

## Known Limitations
- `WhitelistPlatforms` lists only `IOS` and is a deprecated key; Android works today, but the descriptor does not say so. PR #57 replaces it with `PlatformAllowList: [IOS, Mac]`.
- `EnabledByDefault: false`, but `docs/Installation.md` does not tell customers to enable the plugin.
- No Fab/Marketplace package or release automation; releases are manual (see Alice's release process).

---

## Dependencies
```mermaid
flowchart LR
    F028["F-028 · Plugin Descriptor, Versioning and Distribution"]:::buildAndPackaging
    classDef buildAndPackaging fill:#7048E8,color:#fff
```

No dependencies: Packaging metadata; F-006 reads the version from it.
