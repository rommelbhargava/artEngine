# SCENE-001 validation

## Delivered behavior

`art_scene_core` is a CPU-only static library with a public `Scene` contract. It depends publicly on `art_core` for generational identity and errors, and on `art_asset_core` only for opaque asset-reference handle types. It does not depend on an RHI, renderer, render graph, QHWI, editor or MCP adapter.

The scene owns entities. Creation returns a scene-scoped `EntityId`; deletion recursively removes descendants, increments slot generation, and makes stale or foreign handles return a structured `NotFound` error. Parenting rejects self-parenting and ancestor cycles. `Inspect` returns a value snapshot with a derived column-major world matrix, so a parent transform propagates to descendants without a renderer-owned cache.

Camera, light and mesh/material reference components are optional values. Scene does not resolve asset readiness: that remains the responsibility of `asset-core` and future validated commands.

## Incremental extraction contract

Every observable mutation appends a `SceneChange` with a monotonic revision and one of `Created`, `Destroyed`, `Hierarchy`, `Transform`, `Camera`, `Light`, or `Mesh`. `DrainChanges()` transfers and clears the pending journal. A future render-scene extractor can update only affected derived records, then call `Inspect` for current state. Snapshots and drained changes are independent values and remain readable after later scene mutations.

## Verification

Configured with `cmake --preset windows-full`, then built `art_scene_tests` and `art_scene_header_checks` in Debug. Focused discovery:

```text
ctest --test-dir out/build/windows-full -C Debug -R "^scene\\." --output-on-failure
4/4 tests passed
```

The tests cover component operations, hierarchy transforms and cycles, subtree deletion/stale handles, and ordered/cleared change records.
