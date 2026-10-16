# engine-command

Status: Implemented for CMD-001. Layer: 3. Target: `art_engine_command`.

## Purpose and ownership

Validated command schemas, IDs, structured results, transactions, undo metadata and a synchronous dispatch interface.

`CommandProcessor` mutates injected asset/scene state synchronously; a future runtime owns queueing and calls it at its safe point. The processor has no runtime, renderer, transport or importer dependency.

## Dependency contract

Allowed direct dependencies: core, diagnostics, asset-core, scene-core.

No engine-runtime or renderer implementation dependencies. EngineRuntime references in ARC-002 pseudocode are implemented as a narrow dispatch interface.

Dependencies listed here are permissions, not requirements to link everything. Public headers live in `include/art/engine-command/`; private code lives in `src/`. Link only public API requirements as PUBLIC; keep adapter dependencies PRIVATE. All APIs must document thread affinity and asynchronous completion. Handles borrow identity; runtime failures return Result.

## CMD-001 delivery

`CommandProcessor.hpp` supplies one value schema for import intent, entity creation, material-grid creation, camera updates, feature settings and capture requests. It validates a transaction before changing state, returns structured errors for invalid data, journals successful commands, and supports reverse-order undo and replay.

Import and capture commands record validated intent. They deliberately do not call a concrete importer or renderer: integrations and runtime dispatch use the same schema without becoming dependencies of this module. Entity and grid commands mutate `scene-core`; camera/feature/capture/import state is reversible. All calls are externally serialized.

`tests/command_processor_tests.cpp` covers validation before transaction mutation, material-grid undo, command replay, camera/feature/capture undo, and the public-header standalone check. See [validation](../../docs/command-validation.md).

## References

- [Project overview](../../README.md)
- [Architecture rules](../../docs/architecture/ARC-002-module-boundaries.md)
- [Decision register](../../docs/architecture/ARC-003-decisions.md)
- [Backlog](../../TASKS.md)
