# mcp-server

Status: MCP-001 complete for the stdio JSON-RPC adapter. Layer: 7. Target: `art_mcp_server`.

## Purpose and ownership

MCP schema validation, permission checks, command translation, result serialization and capability inspection.

Server owns transport sessions; runtime owns command execution. Disconnect/cancellation semantics are documented.

## Dependency contract

Allowed direct dependencies: core, diagnostics, engine-command; narrow dispatch interface.

No QHWI or private renderer/memory/graph access. Queue commands; never mutate from networking threads.

Dependencies listed here are permissions, not requirements to link everything. Public headers live in `include/art/mcp-server/`; private code lives in `src/`. Link only public API requirements as PUBLIC; keep adapter dependencies PRIVATE. All APIs must document thread affinity and asynchronous completion. Handles borrow identity; runtime failures return Result.

## Initial delivery

Backlog: MCP-001. Acceptance: Requests match CLI semantics; invalid paths/arguments are rejected; results carry command IDs and errors.

The adapter uses newline-delimited JSON-RPC 2.0 over stdin/stdout, exposes
initialize/tool discovery plus inspect/import/material-grid/feature/capture/undo,
correlates numeric request IDs, rejects imports outside configured roots, and
serializes command failures as JSON-RPC errors. `art_mcp_server_stdio` is the
transport executable; `art_mcp_server_check` covers parity, capability discovery
and path rejection.

## References

- [Project overview](../../README.md)
- [Architecture rules](../../docs/architecture/ARC-002-module-boundaries.md)
- [Decision register](../../docs/architecture/ARC-003-decisions.md)
- [Backlog](../../TASKS.md)
