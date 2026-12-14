---
id: F-021
name: SKAdNetwork Control (iOS)
type: measurement
platform: ios
status: active
last_verified: 2026-12-14
depends_on: [F-001, F-002]
---

## Business Purpose
Lets apps turn off the SDK's SKAdNetwork handling, and applies a workaround so SKAN rules are resolved even though the SDK is configured after `didFinishLaunching`.

> TODO: enrich from product specs — provide a Notion database URL and re-run Phase 4 to fill this automatically.

---

## Trigger
Inside `configure()` on iOS (only when the dev key / Apple App ID gate passes).

---

## Call Chain
Paths in brackets are relative to `AppsFlyerSDK/Source/AppsFlyerSDK/`; `file:symbol` names the function.

```
configure()                                                  [Private/AppsFlyerSDKBlueprint.cpp:configure]
  → [AppsFlyerLib shared].disableSKAdNetwork = bDisableSKAdNetwork
  → SEL __willResolveSKRules: ; if [AppsFlyerLib respondsToSelector:] → objc_msgSend(AppsFlyer, sel, 2)   ("SKAdNewtork request configuration workaround")
```

---

## Files
| File | Role |
|------|------|
| `AppsFlyerSDK/Source/AppsFlyerSDK/Public/AppsFlyerSDKSettings.h` | `bDisableSKAdNetwork` |
| `AppsFlyerSDK/Source/AppsFlyerSDK/Private/AppsFlyerSDKBlueprint.cpp` | `configure()`, `bypassDidFinishLaunchingWithOption` typedef |

---

## Input / Output
| | |
|--|--|
| **Input** | Setting flag. |
| **Output** | SDK SKAN behaviour. |

---

## Tests
No automated tests exist in this repository and there is no CI build.

---

## Known Limitations
- The workaround calls a private SDK selector via `objc_msgSend`; if the SDK renames it the call is silently skipped (guarded by `respondsToSelector:`).
- No AdAttributionKit or SKAN conversion-value API is exposed.

---

## Dependencies
```mermaid
flowchart LR
    F021["F-021 · SKAdNetwork Control (iOS)"]:::measurement
    F001["F-001 · SDK Initialization (configure at module startup)"]:::sdkCore
    F002["F-002 · Plugin Project Settings"]:::sdkCore
    F021 -->|"applied during"| F001
    F021 -->|"flag read from"| F002
    classDef sdkCore fill:#4C6EF5,color:#fff
    classDef measurement fill:#E8590C,color:#fff
```
