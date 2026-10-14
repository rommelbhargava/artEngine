# qhwi-adapter

Status: Planned implementation. Layer: adapter. Proposed target: `art_qhwi_adapter`.

## Purpose and ownership

QHWI initialization, backend selection, native translation, submission, synchronization and capability probing.

Adapter owns native objects implementing RHI resources; explicit completion drives destruction.

## Dependency contract

Allowed direct dependencies: core, diagnostics, rhi; pinned external QHWI.

No renderer, scene or MCP. Only this target exposes QHWI privately. No vendor identity/version is assumed yet.

Dependencies listed here are permissions, not requirements to link everything. Public headers live in `include/art/qhwi-adapter/`; private code lives in `src/`. Link only public API requirements as PUBLIC; keep adapter dependencies PRIVATE. All APIs must document thread affinity and asynchronous completion. Handles borrow identity; runtime failures return Result.

## Initial delivery

Backlog: QHWI-001, QHWI-002. Acceptance: Recorded capability matrix, resource round trips, triangle presentation, resize and teardown pass before adoption.

Implementation adds this explicit target and focused tests; no C++ or build target exists in this documentation package yet.

## References

- [Project overview](../../README.md)
- [Architecture rules](../../docs/architecture/ARC-002-module-boundaries.md)
- [Decision register](../../docs/architecture/ARC-003-decisions.md)
- [Backlog](../../TASKS.md)
