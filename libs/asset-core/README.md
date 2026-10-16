# asset-core

Status: ASSET-001 implemented. Layer: 1. Target: `art_asset_core`.

## Purpose and ownership

`asset-core` owns CPU asset identities, metadata, dependency edges, explicit loading state, failure details, and CPU payload bytes. `AssetRegistry` is the sole owner of every `AssetInfo` and payload it exposes. `AssetId` is an identity handle only; it never implies GPU residency, an RHI resource, or a renderer cache.

The module depends only on `core`. It has no RHI, graphics SDK, renderer, render-graph, QHWI, importer, or asynchronous-runtime dependency.

## Public contract

Public headers live in `include/art/asset-core/`. The registry accepts a non-empty, registry-unique asset name and returns an `AssetId` scoped to that registry. A handle from a different registry, an invalid handle, or a missing name returns a structured `Result` error.

An asset follows this one-way lifecycle:

```text
Registered --BeginLoad--> Loading --CompleteLoad--> Ready
                                  \\--FailLoad-----> Failed
```

`AddDependency` is permitted only while the dependent asset is `Registered`. It requires an existing asset from the same registry. Duplicate edges are idempotent. Cycle detection rejects the attempted edge and rolls it back. `CompleteLoad` requires every direct dependency to be `Ready`; otherwise it returns `DependencyFailed` and leaves the asset `Loading`. `FailLoad` clears payload bytes and retains the supplied structured error for inspection.

`Inspect` returns a value copy of current metadata. `Payload` returns a read-only span only when the asset is `Ready`. Any registry mutation or destruction invalidates returned spans. The first release has no removal or retry operation, so successfully registered handles retain generation `1` until registry destruction.

All calls require external synchronization: the registry is intentionally not thread-safe. Ordinary C++ allocation failures may propagate. `Result` describes expected runtime and input errors.

## Example and validation

`examples/asset-registry-basic` demonstrates a headless texture/material dependency flow. The focused tests cover payload inspection, explicit lifecycle transitions, failed loads, missing and foreign IDs, duplicate names, dependency readiness, and cycle rejection.

```powershell
cmake --preset windows-full
cmake --build --preset windows-full --target art_asset_registry_tests art_asset_registry_basic
ctest --preset windows-full -R '^(asset\\.|art.asset_registry_basic)$' --output-on-failure
```

See [asset registry validation](../../docs/asset-registry-validation.md) and [ASSET-001](../../TASKS.md#asset-001).

## Deliberately deferred

Asset removal, generation recycling, retries, asynchronous loading, importer adapters, GPU upload/residency, and streaming policy belong to later tickets. `IMPORT-001` may populate this registry without allowing importer-specific types into this public API.

## References

- [Project overview](../../README.md)
- [Architecture rules](../../docs/architecture/ARC-002-module-boundaries.md)
- [Decision register](../../docs/architecture/ARC-003-decisions.md)
- [Backlog](../../TASKS.md)
