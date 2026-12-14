---
id: F-026
name: iOS Framework and Build Rules
type: buildAndPackaging
platform: ios
status: active
last_verified: 2026-12-14
depends_on: []
---

## Business Purpose
Links the AppsFlyer iOS SDK and the system frameworks it needs into the game, so the Objective-C++ code compiles and runs.

> TODO: enrich from product specs — provide a Notion database URL and re-run Phase 4 to fill this automatically.

---

## Trigger
UnrealBuildTool, when building for `UnrealTargetPlatform.IOS`.

---

## Call Chain
Paths in brackets are relative to `AppsFlyerSDK/Source/AppsFlyerSDK/`; `file:symbol` names the function.

```
AppsFlyerSDK.Build.cs : ModuleRules                                   [AppsFlyerSDK.Build.cs]
  PublicDependencyModuleNames: Engine, Core, CoreUObject, Projects ; PrivateIncludePathModuleNames: Settings
  IOS → PublicSystemLibraryPaths += <xcode-select -p>/Toolchains/XcodeDefault.xctoolchain/usr/lib/swift/iphoneos, /usr/lib/swift
      → PublicAdditionalFrameworks += Framework("AppsFlyerLib", "../ThirdParty/iOS/AppsFlyerLib.embeddedframework.zip")
      → PublicFrameworks += AdSupport, iAd, CoreTelephony, Security, SystemConfiguration, CFNetwork
      → AdditionalPropertiesForReceipt("IOSPlugin", AppsFlyer_UPL_IOS.xml)   (UPL only logs "iOS AppsFlyerSDK Init")
```

---

## Files
| File | Role |
|------|------|
| `AppsFlyerSDK/Source/AppsFlyerSDK/AppsFlyerSDK.Build.cs` | Module rules |
| `AppsFlyerSDK/Source/ThirdParty/iOS/AppsFlyerLib.embeddedframework.zip` | `AppsFlyerLib.framework` 6.18.0 (`CFBundleVersion`), MinimumOSVersion 12.0 |
| `AppsFlyerSDK/Source/AppsFlyerSDK/AppsFlyer_UPL_IOS.xml` | iOS UPL (log only) |

---

## Input / Output
| | |
|--|--|
| **Input** | Target platform. |
| **Output** | Linked framework and Swift runtime search paths. |

---

## Tests
No automated tests exist in this repository and there is no CI build.

---

## Known Limitations
- The framework is a binary zip replaced wholesale on each SDK bump; there is no CocoaPods/SPM resolution and no checksum.
- `GetSwiftStandardLibraryLinkPath` shells out to `xcode-select` at build-rules time, so iOS builds need a Mac with Xcode selected.
- Links the long-deprecated `iAd` framework.
- The plugin's own `.gitignore` excludes `*.a`/`*.dylib` etc.; the framework ships only because it is zipped.

---

## Dependencies
```mermaid
flowchart LR
    F026["F-026 · iOS Framework and Build Rules"]:::buildAndPackaging
    classDef buildAndPackaging fill:#7048E8,color:#fff
```

No dependencies: Build-time input; runtime features depend on it.
