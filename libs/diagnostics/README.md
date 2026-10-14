# diagnostics

Status: Planned implementation. Layer: 0. Proposed target: `art_diagnostics`.

## Purpose and ownership

Logging, assertions, diagnostic events and instrumentation sink interfaces.

Hosts own sinks; registration lifetimes are explicit. Emission must declare synchronization and reentrancy.

## Dependency contract

Allowed direct dependencies: core.

No scene, renderer, executors, QHWI or UI dependency. Visualization belongs to clients.

Dependencies listed here are permissions, not requirements to link everything. Public headers live in `include/art/diagnostics/`; private code lives in `src/`. Link only public API requirements as PUBLIC; keep adapter dependencies PRIVATE. All APIs must document thread affinity and asynchronous completion. Handles borrow identity; runtime failures return Result.

## Initial delivery

Backlog: CORE-002. Acceptance: A headless sink records events; disabled instrumentation has bounded overhead; concurrent emission is verified.

ARC-004 supplies an INTERFACE scaffold target and public/private directory layout. Functional C++ implementations and focused behavioral tests remain pending under the tickets above.

## References

- [Project overview](../../README.md)
- [Architecture rules](../../docs/architecture/ARC-002-module-boundaries.md)
- [Decision register](../../docs/architecture/ARC-003-decisions.md)
- [Backlog](../../TASKS.md)
