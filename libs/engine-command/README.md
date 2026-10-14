# engine-command

Status: Planned implementation. Layer: 3. Proposed target: `art_engine_command`.

## Purpose and ownership

Validated command schemas, IDs, structured results, serialization, transaction and undo metadata, and dispatch interface.

Queue owns submitted payloads; runtime handlers mutate state at a documented safe point.

## Dependency contract

Allowed direct dependencies: core, diagnostics, asset-core, scene-core.

No engine-runtime or renderer implementation dependencies. EngineRuntime references in ARC-002 pseudocode are implemented as a narrow dispatch interface.

Dependencies listed here are permissions, not requirements to link everything. Public headers live in `include/art/engine-command/`; private code lives in `src/`. Link only public API requirements as PUBLIC; keep adapter dependencies PRIVATE. All APIs must document thread affinity and asynchronous completion. Handles borrow identity; runtime failures return Result.

## Initial delivery

Backlog: CMD-001. Acceptance: CLI and MCP invoke identical commands; invalid commands cause no partial mutation; replay and undo are tested.

ARC-004 supplies an INTERFACE scaffold target and public/private directory layout. Functional C++ implementations and focused behavioral tests remain pending under the tickets above.

## References

- [Project overview](../../README.md)
- [Architecture rules](../../docs/architecture/ARC-002-module-boundaries.md)
- [Decision register](../../docs/architecture/ARC-003-decisions.md)
- [Backlog](../../TASKS.md)
