---
id: F-011
name: ATT Wait Timeout
type: privacyAndIdentity
platform: ios
status: active
last_verified: 2026-12-14
depends_on: [F-004]
---

## Business Purpose
Lets the SDK hold the install request until the user answers the App Tracking Transparency prompt (or the timeout expires), so the IDFA can be included when consent is given.

> TODO: enrich from product specs — provide a Notion database URL and re-run Phase 4 to fill this automatically.

---

## Trigger
Must be called before the first `start()`, so auto-start has to be disabled (`docs/API.md`).

---

## Call Chain
Paths in brackets are relative to `AppsFlyerSDK/Source/AppsFlyerSDK/`; `file:symbol` names the function.

```
UAppsFlyerSDKBlueprint::waitForATTUserAuthorizationWithTimeoutInterval(int)   ("AppsFlyerSDK wait for user authorization")
    [Private/AppsFlyerSDKBlueprint.cpp:waitForATTUserAuthorizationWithTimeoutInterval]
  iOS → dispatch_async(main) → [[AppsFlyerLib shared] waitForATTUserAuthorizationWithTimeoutInterval:]
  Android / other → no-op
```

---

## Files
| File | Role |
|------|------|
| `AppsFlyerSDK/Source/AppsFlyerSDK/Public/AppsFlyerSDKBlueprint.h` | Declaration |
| `AppsFlyerSDK/Source/AppsFlyerSDK/Private/AppsFlyerSDKBlueprint.cpp` | Implementation |

---

## Input / Output
| | |
|--|--|
| **Input** | Timeout in seconds (`int`). |
| **Output** | None. |

---

## Tests
No automated tests exist in this repository and there is no CI build.

---

## Known Limitations
- Ineffective with auto-start on, because `configure()` starts the SDK before any Blueprint runs.
- The plugin does not show the ATT prompt itself; the app must request tracking authorization (e.g. via an engine or third-party plugin).

---

## Dependencies
```mermaid
flowchart LR
    F011["F-011 · ATT Wait Timeout"]:::privacyAndIdentity
    F004["F-004 · SDK Start (auto-start and manual start)"]:::sdkCore
    F011 -->|"delays the first launch of"| F004
    classDef sdkCore fill:#4C6EF5,color:#fff
    classDef privacyAndIdentity fill:#12B886,color:#fff
```
