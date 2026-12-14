---
id: F-019
name: Currency Code (iOS setting)
type: measurement
platform: ios
status: active
last_verified: 2026-12-14
depends_on: [F-001, F-002]
---

## Business Purpose
Sets the default currency for revenue events so revenue without an explicit currency is interpreted correctly.

> TODO: enrich from product specs — provide a Notion database URL and re-run Phase 4 to fill this automatically.

---

## Trigger
`currencyCode` setting ("Currency Code(Only iOS)"), applied in `configure()` if non-empty.

---

## Call Chain
Paths in brackets are relative to `AppsFlyerSDK/Source/AppsFlyerSDK/`; `file:symbol` names the function.

```
configure() → iOS: if !AppsFlyerIsEmptyValue(currencyCode) → [AppsFlyerLib shared].currencyCode = currencyCode
```

---

## Files
| File | Role |
|------|------|
| `AppsFlyerSDK/Source/AppsFlyerSDK/Public/AppsFlyerSDKSettings.h` | `currencyCode` |
| `AppsFlyerSDK/Source/AppsFlyerSDK/Private/AppsFlyerSDKBlueprint.cpp` | `configure()`, `AppsFlyerIsEmptyValue` |

---

## Input / Output
| | |
|--|--|
| **Input** | 3-letter ISO 4217 code. |
| **Output** | SDK default currency on iOS. |

---

## Tests
No automated tests exist in this repository and there is no CI build.

---

## Known Limitations
- Android ignores the setting, although the Android SDK has `setCurrencyCode`.
- No runtime API.

---

## Dependencies
```mermaid
flowchart LR
    F019["F-019 · Currency Code (iOS setting)"]:::measurement
    F001["F-001 · SDK Initialization (configure at module startup)"]:::sdkCore
    F002["F-002 · Plugin Project Settings"]:::sdkCore
    F019 -->|"applied during"| F001
    F019 -->|"value read from"| F002
    classDef sdkCore fill:#4C6EF5,color:#fff
    classDef measurement fill:#E8590C,color:#fff
```
