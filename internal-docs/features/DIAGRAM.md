# AppsFlyer Unreal Plugin — Feature Diagrams

> **Verification status:** Dependency metadata was checked on **2026-12-14** against the module sources, the Android UPL file, the iOS sources, the build rules and the `.uplugin` on `development`. Refresh after PR #57 (SDK 7 RPC migration) lands — see `INDEX.md`.

## Section 1 — Declared Feature Dependencies

`A --> B` means **feature A declares B in `depends_on`**. These are implementation or workflow prerequisites, not related topics. Features without any edge (F-010 Advertising Identifier, F-020 Uninstall Measurement) are omitted.

```mermaid
flowchart TD
    subgraph sdkCoreG ["sdkCore"]
        F001["F-001<br/>SDK Initialization (configure at module startup)"]:::sdkCore
        F002["F-002<br/>Plugin Project Settings"]:::sdkCore
        F003["F-003<br/>Android JNI to GameActivity Bridge (UPL)"]:::sdkCore
        F004["F-004<br/>SDK Start (auto-start and manual start)"]:::sdkCore
        F005["F-005<br/>Callbacks Component and Game-Thread Dispatch"]:::sdkCore
        F006["F-006<br/>Plugin Metadata Reporting (setPluginInfo)"]:::sdkCore
        F007["F-007<br/>Debug Logging"]:::sdkCore
    end
    subgraph privacyAndIdentityG ["privacyAndIdentity"]
        F008["F-008<br/>Customer User ID"]:::privacyAndIdentity
        F009["F-009<br/>AppsFlyer UID"]:::privacyAndIdentity
        F011["F-011<br/>ATT Wait Timeout"]:::privacyAndIdentity
        F012["F-012<br/>TCF Data Collection"]:::privacyAndIdentity
        F013["F-013<br/>Manual Consent (SetConsentData)"]:::privacyAndIdentity
        F014["F-014<br/>Legacy GDPR Consent (deprecated)"]:::privacyAndIdentity
        F015["F-015<br/>Android App Set ID Opt-Out"]:::privacyAndIdentity
    end
    subgraph measurementG ["measurement"]
        F016["F-016<br/>In-App Event Logging"]:::measurement
        F017["F-017<br/>Ad Revenue Logging"]:::measurement
        F018["F-018<br/>Additional Custom Data"]:::measurement
        F019["F-019<br/>Currency Code (iOS setting)"]:::measurement
        F021["F-021<br/>SKAdNetwork Control (iOS)"]:::measurement
    end
    subgraph purchaseValidationG ["purchaseValidation"]
        F022["F-022<br/>Validate and Log In-App Purchase (VAL V2)"]:::purchaseValidation
    end
    subgraph deepLinkingG ["deepLinking"]
        F023["F-023<br/>Install Conversion Data (deferred deep linking)"]:::deepLinking
        F024["F-024<br/>App Open Attribution (direct deep linking)"]:::deepLinking
        F025["F-025<br/>iOS URL Open Handling"]:::deepLinking
    end
    subgraph buildAndPackagingG ["buildAndPackaging"]
        F026["F-026<br/>iOS Framework and Build Rules"]:::buildAndPackaging
        F027["F-027<br/>Android Gradle Dependencies and Manifest (UPL)"]:::buildAndPackaging
        F028["F-028<br/>Plugin Descriptor, Versioning and Distribution"]:::buildAndPackaging
    end
    F001 --> F002
    F001 --> F003
    F001 --> F026
    F003 --> F027
    F004 --> F001
    F004 --> F002
    F004 --> F003
    F006 --> F001
    F006 --> F003
    F006 --> F028
    F007 --> F001
    F007 --> F002
    F008 --> F003
    F009 --> F003
    F011 --> F004
    F012 --> F001
    F012 --> F002
    F012 --> F003
    F013 --> F003
    F014 --> F003
    F015 --> F001
    F015 --> F002
    F015 --> F003
    F016 --> F003
    F017 --> F003
    F018 --> F003
    F019 --> F001
    F019 --> F002
    F021 --> F001
    F021 --> F002
    F022 --> F005
    F023 --> F001
    F023 --> F004
    F023 --> F005
    F024 --> F001
    F024 --> F004
    F024 --> F005
    F024 --> F025
    F025 --> F001
    classDef sdkCore fill:#4C6EF5,color:#fff
    classDef privacyAndIdentity fill:#12B886,color:#fff
    classDef measurement fill:#E8590C,color:#fff
    classDef purchaseValidation fill:#F59F00,color:#fff
    classDef deepLinking fill:#E64980,color:#fff
    classDef buildAndPackaging fill:#7048E8,color:#fff
```

---

## Section 2 — Build and Startup Flow

Chronological, not a `depends_on` graph. Build-time features prepare the native project; at runtime the module's `StartupModule` runs `configure()` before any game code, then either auto-starts the SDK or waits for the app to call `start()`.

```mermaid
flowchart LR
    subgraph build ["Packaging (UnrealBuildTool)"]
        F028["F-028 · .uplugin loaded<br/>(module AppsFlyerSDK)"]:::buildAndPackaging
        F027["F-027 · Android UPL<br/>Gradle deps, permissions,<br/>GameActivity Java"]:::buildAndPackaging
        F026["F-026 · iOS framework zip,<br/>system frameworks, Swift libs"]:::buildAndPackaging
    end
    MOD["FAppsFlyerSDK::StartupModule"]:::sdkCore
    F002["F-002 · RegisterSettings<br/>(read UAppsFlyerSDKSettings)"]:::sdkCore
    F001["F-001 · configure()<br/>Android / iOS only"]:::sdkCore
    F006["F-006 · setPluginInfo"]:::sdkCore
    CFG["Settings applied<br/>TCF F-012, AppSetId F-015 (Android)<br/>SKAN F-021, currency F-019, debug F-007 (iOS)"]:::config
    IOSREG["iOS only: OnOpenURL F-025,<br/>UE4AFSDKDelegate F-023/F-024"]:::deepLinking
    AUTO{"bEnableAutoStart?"}:::config
    F004["F-004 · start<br/>(Android: init + start)"]:::sdkCore
    APP["App BeginPlay:<br/>consent F-013, CUID F-008,<br/>ATT wait F-011, additional data F-018<br/>then start()"]:::config
    CB["F-005 · UAppsFlyerSDKCallbacks<br/>OnConversionDataReceived (F-023)"]:::sdkCore
    F028 --> MOD
    F027 -.-> F001
    F026 -.-> F001
    MOD --> F002 --> F001 --> F006 --> CFG --> IOSREG --> AUTO
    AUTO -->|yes| F004
    AUTO -->|no| APP --> F004
    F004 --> CB
    classDef sdkCore fill:#4C6EF5,color:#fff
    classDef deepLinking fill:#E64980,color:#fff
    classDef buildAndPackaging fill:#7048E8,color:#fff
    classDef config fill:#495057,color:#fff
```

On Android `configure()` calls `afSetPluginInfo`, then the TCF and App Set ID methods, then `afStart` (which is also where the conversion listener is created). On iOS everything after the dev-key/`appleAppID` check runs in one `dispatch_async` block on the main queue. Pre-start configuration from game code only reaches the first launch when auto-start is off.

---

## Section 3 — Dependency Table

| Feature | Depends On | Note |
|---------|------------|------|
| F-001 · SDK Initialization (configure at module startup) | F-002 · Plugin Project Settings | reads dev key and flags from |
| F-001 · SDK Initialization (configure at module startup) | F-003 · Android JNI to GameActivity Bridge (UPL) | Android calls go through |
| F-001 · SDK Initialization (configure at module startup) | F-026 · iOS Framework and Build Rules | iOS links AppsFlyerLib from |
| F-003 · Android JNI to GameActivity Bridge (UPL) | F-027 · Android Gradle Dependencies and Manifest (UPL) | Java code and SDK dependency injected by |
| F-004 · SDK Start (auto-start and manual start) | F-001 · SDK Initialization (configure at module startup) | configured and auto-started by |
| F-004 · SDK Start (auto-start and manual start) | F-002 · Plugin Project Settings | reads dev key / debug / auto-start from |
| F-004 · SDK Start (auto-start and manual start) | F-003 · Android JNI to GameActivity Bridge (UPL) | Android start goes through |
| F-006 · Plugin Metadata Reporting (setPluginInfo) | F-001 · SDK Initialization (configure at module startup) | sent during |
| F-006 · Plugin Metadata Reporting (setPluginInfo) | F-003 · Android JNI to GameActivity Bridge (UPL) | Android call goes through |
| F-006 · Plugin Metadata Reporting (setPluginInfo) | F-028 · Plugin Descriptor, Versioning and Distribution | version read from |
| F-007 · Debug Logging | F-001 · SDK Initialization (configure at module startup) | applied by |
| F-007 · Debug Logging | F-002 · Plugin Project Settings | flag read from |
| F-008 · Customer User ID | F-003 · Android JNI to GameActivity Bridge (UPL) | Android call goes through |
| F-009 · AppsFlyer UID | F-003 · Android JNI to GameActivity Bridge (UPL) | Android call goes through |
| F-011 · ATT Wait Timeout | F-004 · SDK Start (auto-start and manual start) | delays the first launch of |
| F-012 · TCF Data Collection | F-001 · SDK Initialization (configure at module startup) | applied during |
| F-012 · TCF Data Collection | F-002 · Plugin Project Settings | flag read from |
| F-012 · TCF Data Collection | F-003 · Android JNI to GameActivity Bridge (UPL) | Android call goes through |
| F-013 · Manual Consent (SetConsentData) | F-003 · Android JNI to GameActivity Bridge (UPL) | Android call goes through |
| F-014 · Legacy GDPR Consent (deprecated) | F-003 · Android JNI to GameActivity Bridge (UPL) | Android call goes through |
| F-015 · Android App Set ID Opt-Out | F-001 · SDK Initialization (configure at module startup) | applied during |
| F-015 · Android App Set ID Opt-Out | F-002 · Plugin Project Settings | flag read from |
| F-015 · Android App Set ID Opt-Out | F-003 · Android JNI to GameActivity Bridge (UPL) | call goes through |
| F-016 · In-App Event Logging | F-003 · Android JNI to GameActivity Bridge (UPL) | Android call goes through |
| F-017 · Ad Revenue Logging | F-003 · Android JNI to GameActivity Bridge (UPL) | Android call goes through |
| F-018 · Additional Custom Data | F-003 · Android JNI to GameActivity Bridge (UPL) | Android call goes through |
| F-019 · Currency Code (iOS setting) | F-001 · SDK Initialization (configure at module startup) | applied during |
| F-019 · Currency Code (iOS setting) | F-002 · Plugin Project Settings | value read from |
| F-021 · SKAdNetwork Control (iOS) | F-001 · SDK Initialization (configure at module startup) | applied during |
| F-021 · SKAdNetwork Control (iOS) | F-002 · Plugin Project Settings | flag read from |
| F-022 · Validate and Log In-App Purchase (VAL V2) | F-005 · Callbacks Component and Game-Thread Dispatch | result broadcast through |
| F-023 · Install Conversion Data (deferred deep linking) | F-001 · SDK Initialization (configure at module startup) | iOS delegate installed by |
| F-023 · Install Conversion Data (deferred deep linking) | F-004 · SDK Start (auto-start and manual start) | Android listener created by |
| F-023 · Install Conversion Data (deferred deep linking) | F-005 · Callbacks Component and Game-Thread Dispatch | delivered through |
| F-024 · App Open Attribution (direct deep linking) | F-001 · SDK Initialization (configure at module startup) | iOS delegate installed by |
| F-024 · App Open Attribution (direct deep linking) | F-004 · SDK Start (auto-start and manual start) | Android listener created by |
| F-024 · App Open Attribution (direct deep linking) | F-005 · Callbacks Component and Game-Thread Dispatch | intended delivery through |
| F-024 · App Open Attribution (direct deep linking) | F-025 · iOS URL Open Handling | iOS links reach the SDK through |
| F-025 · iOS URL Open Handling | F-001 · SDK Initialization (configure at module startup) | registered during |
