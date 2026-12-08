# af-schema-compiler

A build-time tool that generates the Unreal plugin's SDK 7 API from `schema/`. It is never shipped
in the plugin.

The model and the schema rules are ported from the Cocos2d-x plugin's generator, reference
commit `2b79296`. Only the Unreal emitter lives here.

## Usage

```bash
scripts/codegen/run.sh            # build the tool and regenerate
scripts/codegen/run.sh --check    # exit 3 if the committed outputs are stale
```

Directly: `af-schema-compiler --repo-root <repo> [--output-root <dir>] [--check]`.

Exit codes: `0` ok, `1` input or schema error, `2` the version pin does not match the schema, `3` stale outputs (`--check`).

Inputs: `schema/appsflyer-plugins-rpc-schema.json`, `schema/rpc-schema.version`, `version/plugin-version.json`.

## Output

The tool owns `Public/Generated` and `Private/Generated`. It deletes any file there that it did not generate.

| File | Contents |
| --- | --- |
| `Public/Generated/AppsFlyerSchemaTypes.h` | `UENUM`s and params `USTRUCT`s (public methods only) |
| `Public/Generated/AppsFlyerApi.h`, `Private/Generated/AppsFlyerApi.cpp` | `FAppsFlyerApi`: the C++ API, returning `TAppsFlyerTask` |
| `Public/Generated/AppsFlyerSDKLibrary.h/.cpp` | `UAppsFlyerSDKLibrary`: one Blueprint node per public method |
| `Public/Generated/AppsFlyerPluginMetadata.h` | Plugin ID, plugin version and schema version |
| `Private/Generated/AppsFlyerSchemaEncoding.h/.cpp` | Struct to public-params JSON encoders |
| `Private/Generated/AppsFlyerRpcMethods.cpp` | The method table used by the RPC core. Standard C++ only, with wire names, mappings, value maps and callbacks |

## Rules

- **Visibility:** `plugins.unreal`, else `plugins.default`, else public.
  - `public` methods get the API, Blueprint and types.
  - `internal` methods (for example `setPluginInfo`) are only in the method table.
  - `none` methods are left out.
- **Names:** the API keeps schema names in PascalCase. `UnrealEmitOptions::renames` can change the API name; the wire name never changes. The Unreal rename table is empty.
- **Optional fields:**
  - A field with a schema default starts at that default and is always sent.
  - A field with no default, or a nullable field, gets a `bHas<Field>` flag and is left out while the flag is false.
- **Enum transforms:** a transform without a `valueMap` (`androidLogLevel`, `androidPurchaseType`, `iosPurchaseType`) is a built-in. Every enum value must map to a wire value, or generation fails.
- **UHT safety:** names that differ only by case are rejected, because UHT ignores case.

## Tests

```bash
cmake -S tools/af-schema-compiler -B tools/af-schema-compiler/build
cmake --build tools/af-schema-compiler/build
ctest --test-dir tools/af-schema-compiler/build --output-on-failure
```

`tests/generator_tests.cpp` covers T-GEN-02 to T-GEN-13 in `internal-docs/sdk7-rpc-migration/phase-1-test-plan.md`.
