# scene-core

Status: Implemented for SCENE-001. Layer: 2. Target: `art_scene_core`.

## Purpose and ownership

Authoritative CPU-side entities, transforms, hierarchy, cameras, lights and asset references.

`Scene` owns entity lifetime. `EntityId` is generation-checked and scoped to one scene. `Inspect` copies readable state; `DrainChanges` transfers an ordered edit journal to consumers. Mutation is externally serialized.

## Dependency contract

Allowed direct dependencies: core, diagnostics, asset-core.

No renderer, render-graph, QHWI, MCP or editor. task-core is optional only with an explicit need.

Dependencies listed here are permissions, not requirements to link everything. Public headers live in `include/art/scene-core/`; private code lives in `src/`. Link only public API requirements as PUBLIC; keep adapter dependencies PRIVATE. All APIs must document thread affinity and asynchronous completion. Handles borrow identity; runtime failures return Result.

## SCENE-001 delivery

`Scene.hpp` provides:

- creation, recursive subtree deletion and stale/foreign-handle rejection;
- cycle-safe parenting and on-demand column-major world transform propagation;
- optional camera, light and mesh/material asset-reference components;
- monotonically revised create, destroy, hierarchy, transform and component change records.

The scene validates entity identity only. Asset references are opaque `asset-core` handles; readiness and type validation remain an asset/command concern. All public calls are synchronous and must be externally serialized. Drained values have no borrow on scene storage.

`tests/scene_tests.cpp` covers headless components, transform propagation, hierarchy-cycle rejection, recursive deletion/stale handles and edit draining. See [validation](../../docs/scene-validation.md).

## References

- [Project overview](../../README.md)
- [Architecture rules](../../docs/architecture/ARC-002-module-boundaries.md)
- [Decision register](../../docs/architecture/ARC-003-decisions.md)
- [Backlog](../../TASKS.md)
