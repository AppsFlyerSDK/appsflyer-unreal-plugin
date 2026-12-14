---
id: F-027
name: Android Gradle Dependencies and Manifest (UPL)
type: buildAndPackaging
platform: android
status: active
last_verified: 2026-12-14
depends_on: []
---

## Business Purpose
Pulls the AppsFlyer Android SDK and Install Referrer into the generated Gradle project, adds the required permissions and injects the Java bridge methods into `GameActivity`.

> TODO: enrich from product specs — provide a Notion database URL and re-run Phase 4 to fill this automatically.

---

## Trigger
UnrealBuildTool / UPL when packaging for Android (`AdditionalPropertiesForReceipt("AndroidPlugin", ...)` in `AppsFlyerSDK.Build.cs`).

---

## Call Chain
Paths in brackets are relative to `AppsFlyerSDK/Source/AppsFlyerSDK/`; `file:symbol` names the function.

```
AppsFlyer_UPL_Android.xml                                                   [AppsFlyer_UPL_Android.xml]
  <buildGradleAdditions>      → repositories { mavenCentral() }
                                dependencies { com.android.installreferrer:installreferrer:2.2 ; com.appsflyer:af-android-sdk:6.18.0 }
                                compileOptions Java 1.8
  <buildscriptGradleAdditions> → mavenCentral()
  <gradleProperties>          → org.gradle.jvmargs='-Dfile.encoding=UTF-8'
  <androidManifestUpdates>    → INTERNET, ACCESS_NETWORK_STATE
  <gameActivityImportAdditions> / <gameActivityClassAdditions> → bridge methods (F-003)
```

---

## Files
| File | Role |
|------|------|
| `AppsFlyerSDK/Source/AppsFlyerSDK/AppsFlyer_UPL_Android.xml` | All Android build/manifest/Java additions |
| `AppsFlyerSDK/Source/AppsFlyerSDK/AppsFlyerSDK.Build.cs` | Registers the UPL file and the JNI include path |

---

## Input / Output
| | |
|--|--|
| **Input** | Target platform. |
| **Output** | Gradle dependencies, manifest permissions, `GameActivity` Java additions. |

---

## Tests
No automated tests exist in this repository and there is no CI build.

---

## Known Limitations
- `org.gradle.jvmargs` is overwritten, which can drop memory settings from the project or other plugins.
- No `play-services-ads-identifier` or `play-services-appset` dependency is added; GAID / App Set ID collection depends on what the app already includes.
- No ProGuard/R8 rules are shipped (the SDK AAR provides its own consumer rules).

---

## Dependencies
```mermaid
flowchart LR
    F027["F-027 · Android Gradle Dependencies and Manifest (UPL)"]:::buildAndPackaging
    classDef buildAndPackaging fill:#7048E8,color:#fff
```

No dependencies: Build-time input; F-003 depends on it.
