# scene-core

Status: Planned implementation. Layer: 2. Proposed target: `art_scene_core`.

## Purpose and ownership

Authoritative entities, transforms, hierarchy, cameras, lights and asset references.

Scene owns entities; snapshots/change sets transfer readable state to consumers. Mutation is externally serialized.

## Dependency contract

Allowed direct dependencies: core, diagnostics, asset-core.

No renderer, render-graph, QHWI, MCP or editor. task-core is optional only with an explicit need.

Dependencies listed here are permissions, not requirements to link everything. Public headers live in `include/art/scene-core/`; private code lives in `src/`. Link only public API requirements as PUBLIC; keep adapter dependencies PRIVATE. All APIs must document thread affinity and asynchronous completion. Handles borrow identity; runtime failures return Result.

## Initial delivery

Backlog: SCENE-001. Acceptance: Headless hierarchy and transform tests work; deleted handles fail; change sets identify edits.

ARC-004 supplies an INTERFACE scaffold target and public/private directory layout. Functional C++ implementations and focused behavioral tests remain pending under the tickets above.

## References

- [Project overview](../../README.md)
- [Architecture rules](../../docs/architecture/ARC-002-module-boundaries.md)
- [Decision register](../../docs/architecture/ARC-003-decisions.md)
- [Backlog](../../TASKS.md)
