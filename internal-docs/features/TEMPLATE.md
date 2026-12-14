---
id: F-NNN
name: Feature Name
type: [category]
platform: [platform]
status: active / planned / deprecated / removed
last_verified: YYYY-MM-DD
depends_on: []
---

Metadata rules:

- `type` is one of: `sdkCore`, `privacyAndIdentity`, `measurement`, `purchaseValidation`, `deepLinking`, `buildAndPackaging`.
- `platform` is exactly `android`, `ios` or `both`. Use `both` only when the Android and iOS branches both reach the native SDK; name Editor/desktop no-ops and single-platform behavior in Known Limitations. If PR #57's RPC surface adds Mac support, add `mac`.
- `active` means the current code on `development` implements the feature. Use `deprecated` for APIs marked `DeprecatedFunction`, `removed` for a tombstone that points to the replacement, `planned` only with implementation or release evidence.
- `depends_on` lists only feature IDs required by the implemented capability or its documented workflow. No thematic links and no inverse "is used by" edges. In diagrams `A --> B` means A depends on B.
- Update `last_verified` only after re-reading `Public/AppsFlyerSDKBlueprint.h`, `Private/AppsFlyerSDKBlueprint.cpp`, `AppsFlyer_UPL_Android.xml`, `Private/IOS/*`, `AppsFlyerSDK.Build.cs` and the `.uplugin`. A prose-only edit is not verification.

## Business Purpose
Why this feature exists. What the user or product loses if it is removed.

---

## Trigger
When this feature runs: module startup (`configure()`), a Blueprint/C++ call, a setting, or a native callback. State ordering relative to `start()` (and whether auto-start must be off). If it differs by platform, list each platform.

---

## Call Chain
Paths in brackets are relative to `AppsFlyerSDK/Source/AppsFlyerSDK/`; `file:symbol` names the function.

```
UAppsFlyerSDKBlueprint::method()                [Private/AppsFlyerSDKBlueprint.cpp:method]
  Android → FJavaWrapper::FindMethod("af<Name>", "<JNI sig>") → GameActivity.af<Name>()   [AppsFlyer_UPL_Android.xml]
          → AppsFlyerLib.getInstance().<sdkMethod>()
  iOS     → dispatch_async(main) → [[AppsFlyerLib shared] <selector>]
  other   → no-op / placeholder return
```

---

## Files
| File | Role |
|------|------|

---

## Input / Output
| | |
|--|--|
| **Input** | What comes in (Blueprint-visible types) |
| **Output** | Return value, or which `UAppsFlyerSDKCallbacks` delegate is broadcast |

Say whether the call is synchronous (Android JNI runs on the calling thread; iOS getters run inline) or dispatched (iOS `dispatch_async` main queue), and whether results come back on the game thread through `UAppsFlyerSDKCallbacks`. Keep error broadcasts, silent `NSLog` failures and no-op platforms distinct.

---

## Tests
`path/to/test_file` — what the tests cover.

This repo has no automated tests. Say so, and name the demo code (`UE_5.1_Demo/Demo/Source/Demo/*`) that exercises the feature, if any. A demo call is not a test.

---

## Known Limitations
- Limitation — why it exists, what the risk is

---

## Dependencies
```mermaid
flowchart LR
    FXXX["F-XXX · This Feature"]:::typeA -->|"relationship"| FYYY["F-YYY · Other Feature"]:::typeB
    [classDef blocks — one per category used]
```

If `depends_on` is empty, use a standalone node and one line of prose saying why.
