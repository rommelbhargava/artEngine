# rhi

Status: Planned implementation. Layer: 2. Proposed target: `art_rhi`.

## Purpose and ownership

Engine-facing devices, queues, commands, buffers, textures, pipelines, synchronization, swapchains and capability contracts.

Device owns native resources via typed handles; submitted references remain alive through completion fences.

## Dependency contract

Allowed direct dependencies: core, diagnostics.

No engine features, scene, runtime or QHWI public types. This is an abstraction, not the adapter.

Dependencies listed here are permissions, not requirements to link everything. Public headers live in `include/art/rhi/`; private code lives in `src/`. Link only public API requirements as PUBLIC; keep adapter dependencies PRIVATE. All APIs must document thread affinity and asynchronous completion. Handles borrow identity; runtime failures return Result.

## Initial delivery

Backlog: RHI-001. Acceptance: Backend-neutral headers compile without QHWI; unsupported features and device loss return errors.

ARC-004 supplies an INTERFACE scaffold target and public/private directory layout. Functional C++ implementations and focused behavioral tests remain pending under the tickets above.

## References

- [Project overview](../../README.md)
- [Architecture rules](../../docs/architecture/ARC-002-module-boundaries.md)
- [Decision register](../../docs/architecture/ARC-003-decisions.md)
- [Backlog](../../TASKS.md)
