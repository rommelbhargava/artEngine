# cli

Status: Initial headless command runner implemented. Layer: 7. Target: `art_cli`.

## Purpose and ownership

Headless asset inspection, scene commands, replay, capture and structured output.

CLI owns its runtime/session; command results determine exit status.

## Dependency contract

Allowed direct dependencies: engine-command; engine-runtime for execution, asset-core/importers for inspection modes.

MCP is optional; CLI must function with MCP disabled.

Dependencies listed here are permissions, not requirements to link everything. Public headers live in `include/art/cli/`; private code lives in `src/`. Link only public API requirements as PUBLIC; keep adapter dependencies PRIVATE. All APIs must document thread affinity and asynchronous completion. Handles borrow identity; runtime failures return Result.

## Initial delivery

Backlog: CLI-001. Acceptance: Material matrix can be created headlessly; invalid commands produce nonzero exit and structured errors.

`art_cli` executes validated material-grid and feature commands and emits one
structured JSON result. Invalid arguments return exit code 2; command errors
return exit code 1.

## References

- [Project overview](../../README.md)
- [Architecture rules](../../docs/architecture/ARC-002-module-boundaries.md)
- [Decision register](../../docs/architecture/ARC-003-decisions.md)
- [Backlog](../../TASKS.md)
