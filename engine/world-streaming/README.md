# world-streaming

Status: STREAM-001/002 policy and coordinate slice implemented; asset/GPU residency integration remains open. Layer: 4. Target: `art_world_streaming`.

## Purpose and ownership

World cells, LOD selection, priority, residency requests and load/eviction decisions.

Streaming owns decisions/request state; asset and GPU managers retain actual resource ownership.

## Dependency contract

Allowed direct dependencies: core, diagnostics, asset-core, scene-core, task-core.

No renderer features, MCP or editor. GPU budget coordination uses a residency interface.

Dependencies listed here are permissions, not requirements to link everything. Public headers live in `include/art/world-streaming/`; private code lives in `src/`. Link only public API requirements as PUBLIC; keep adapter dependencies PRIVATE. All APIs must document thread affinity and asynchronous completion. Handles borrow identity; runtime failures return Result.

## Initial delivery

STREAM-001 now provides a deterministic, backend-neutral residency planner. It
selects the nearest cells around a camera cell, bounds loads and evictions per
update, reports deferred cells as missing work, and filters explicitly cancelled
requests. A supplied cell catalog reports unavailable cells separately from
budget-deferred work. Asset loading tokens and GPU residency remain integration work.
`CellCatalog` maps each registered cell to one asset path and rejects duplicate
or empty registrations.
`RebaseCamera` keeps large double-precision world coordinates while producing
small float camera-relative coordinates for rendering.

`art_world_streaming_check` covers nearest-cell ordering, load/eviction budgets,
cancellation, unavailable catalog entries and camera rebasing. Asset loading
tokens, fence-aware GPU residency and runtime integration remain open.

## References

- [Project overview](../../README.md)
- [Architecture rules](../../docs/architecture/ARC-002-module-boundaries.md)
- [Decision register](../../docs/architecture/ARC-003-decisions.md)
- [Backlog](../../TASKS.md)
