# mcp-server

Status: Planned implementation. Layer: 7. Proposed target: `art_mcp_server`.

## Purpose and ownership

MCP schema validation, permission checks, command translation, result serialization and capability inspection.

Server owns transport sessions; runtime owns command execution. Disconnect/cancellation semantics are documented.

## Dependency contract

Allowed direct dependencies: core, diagnostics, engine-command; narrow dispatch interface.

No QHWI or private renderer/memory/graph access. Queue commands; never mutate from networking threads.

Dependencies listed here are permissions, not requirements to link everything. Public headers live in `include/art/mcp-server/`; private code lives in `src/`. Link only public API requirements as PUBLIC; keep adapter dependencies PRIVATE. All APIs must document thread affinity and asynchronous completion. Handles borrow identity; runtime failures return Result.

## Initial delivery

Backlog: MCP-001. Acceptance: Requests match CLI semantics; invalid paths/arguments are rejected; results carry command IDs and errors.

Implementation adds this explicit target and focused tests; no C++ or build target exists in this documentation package yet.

## References

- [Project overview](../../README.md)
- [Architecture rules](../../docs/architecture/ARC-002-module-boundaries.md)
- [Decision register](../../docs/architecture/ARC-003-decisions.md)
- [Backlog](../../TASKS.md)
