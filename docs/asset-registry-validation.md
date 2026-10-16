# ASSET-001 validation

## Scope

ASSET-001 delivers `art_asset_core`, a CPU-only registry with stable per-registry handles, metadata inspection, payload ownership, dependency validation, and explicit loading states. It is headless and does not include RHI, graphics SDK, importer, renderer, or GPU-residency code.

## Contract evidence

`AssetRegistry` owns its stored descriptions, dependency edges, payload bytes, and failure data. Calls are externally synchronized. A returned payload span is invalid after any mutation or registry destruction; inspection returns a value copy. The registry uses the core handle domain allocator, rejects foreign or invalid handles, and currently never removes entries or recycles generations.

The tested transition rules are `Registered -> Loading -> Ready` and `Registered -> Loading -> Failed`. An asset cannot become ready until each direct dependency is ready. Dependencies are accepted only before loading, duplicate edges are idempotent, and a tentative edge is removed if cycle validation fails. Missing, foreign, cyclic, duplicate-name, invalid-state, and failed-dependency paths return structured `Result` errors.

## Local verification

On 2026-10-15, the Windows full Debug configuration built `art_asset_registry_tests` and `art_asset_registry_basic`. The focused CTest selection passed all five checks:

| Check | Result |
|---|---|
| dependency readiness and retained failure context | pass |
| explicit loading-state transitions | pass |
| headless payload inspection | pass |
| missing, foreign, duplicate, and cyclic dependency rejection | pass |
| `art_asset_registry_basic` headless example | pass |

Run the same selection with:

```powershell
cmake --preset windows-full
cmake --build --preset windows-full --target art_asset_registry_tests art_asset_registry_basic
ctest --preset windows-full -R '^(asset\\.|art.asset_registry_basic)$' --output-on-failure
```

## Follow-up

`IMPORT-001` is ready to add a glTF adapter behind the registry boundary. It must preserve the dependency and error contract, record pinned third-party provenance, and keep importer types out of public asset APIs.
