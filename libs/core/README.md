# core

Status: Planned implementation. Layer: 0. Proposed target: `art_core`.

## Purpose and ownership

Minimal engine-independent utilities: typed generational handles, Result<T>, Error, stable IDs and hashing.

Pools own objects; handles borrow identity. Result values own their success or error payload.

## Dependency contract

Allowed direct dependencies: standard library.

No tasks, scene, RHI, renderer, MCP or application dependencies. Keep this target small.

Dependencies listed here are permissions, not requirements to link everything. Public headers live in `include/art/core/`; private code lives in `src/`. Link only public API requirements as PUBLIC; keep adapter dependencies PRIVATE. All APIs must document thread affinity and asynchronous completion. Handles borrow identity; runtime failures return Result.

## Initial delivery

Backlog: CORE-001. Acceptance: Stale and foreign handles are rejected; Result works for values and void; headers compile alone.

ARC-004 supplies an INTERFACE scaffold target and public/private directory layout. Functional C++ implementations and focused behavioral tests remain pending under the tickets above.

## References

- [Project overview](../../README.md)
- [Architecture rules](../../docs/architecture/ARC-002-module-boundaries.md)
- [Decision register](../../docs/architecture/ARC-003-decisions.md)
- [Backlog](../../TASKS.md)
