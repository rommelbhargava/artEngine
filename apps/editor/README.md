# editor

Status: APP-002 complete as a minimal headless editor model. Layer: 7. Targets: `art_editor_model`, `art_editor`.

## Purpose and ownership

Human-facing hierarchy, inspector, material controls, feature selector and diagnostic views.

Application owns runtime and UI; inspect snapshots without racing mutations.

## Dependency contract

Allowed direct dependencies: engine-runtime, engine-command; public diagnostics/inspection interfaces.

Edits use commands, never private renderer objects. Full editor is deferred beyond MVP.

Dependencies listed here are permissions, not requirements to link everything. Public headers live in `include/art/editor/`; private code lives in `src/`. Link only public API requirements as PUBLIC; keep adapter dependencies PRIVATE. All APIs must document thread affinity and asynchronous completion. Handles borrow identity; runtime failures return Result.

## Initial delivery

Backlog: APP-002. Acceptance: Scene edits and feature changes use the same command path as CLI; undo works.

`EditorModel` exposes hierarchy selection, entity inspection, feature changes and
undo through `HeadlessService`. It owns no renderer state and shares command
semantics with CLI/MCP. `art_editor_model_check` validates the command path and
selection snapshot; a complete Dear ImGui editor remains deferred.

## References

- [Project overview](../../README.md)
- [Architecture rules](../../docs/architecture/ARC-002-module-boundaries.md)
- [Decision register](../../docs/architecture/ARC-003-decisions.md)
- [Backlog](../../TASKS.md)
