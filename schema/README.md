# RPC schema

`appsflyer-plugins-rpc-schema.json` describes every AppsFlyer SDK 7 method that plugins expose:
public parameters, results, callbacks, per-plugin visibility, and the Android and iOS wire
names and parameter mappings. The Unreal API in `AppsFlyerSDK/Source/AppsFlyerSDK/*/Generated`
is generated from it.

| File | Purpose |
| --- | --- |
| `appsflyer-plugins-rpc-schema.json` | The schema, committed so builds need no network access |
| `rpc-schema.version` | The pinned version. Must equal `schemaVersion` in the JSON |
| `gar.env.example` | Template for `gar.local.env` (gitignored): `AR_TOKEN`, `RPC_SCHEMA_VERSION` |

The schema is published to Google Artifact Registry as the Maven artifact
`com.appsflyer.plugins:appsflyer-plugins-rpc-schema`. It is not a git repository.

## Updating the schema

```bash
# 1. Set the new version, then download it (needs AR_TOKEN or `gcloud auth login`).
echo 1.4.0 > schema/rpc-schema.version
scripts/download_rpc_schema_from_gar.sh

# 2. Regenerate and check.
scripts/codegen/run.sh
scripts/verify-schema-codegen.sh
scripts/run-core-tests.sh
```

Commit the schema, the version pin and the regenerated files together.
`verify-schema-codegen.sh` fails if any of them is out of step.

`RPC_SCHEMA_VERSION=latest scripts/download_rpc_schema_from_gar.sh` fetches the newest release
without changing the pin. Use it only to look at what changed.
