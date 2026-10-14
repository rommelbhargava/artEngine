# asset-importers

Status: Planned implementation. Layer: adapter. Proposed target: `art_asset_importers`.

## Purpose and ownership

Translate glTF source geometry, materials, images and scene references into engine-owned CPU asset data.

Importer owns temporary parse memory; output asset data owns all retained values.

## Dependency contract

Allowed direct dependencies: core, diagnostics, asset-core; pinned importer libraries.

No GPU upload, renderer or public importer types; rendering conversion happens elsewhere.

Dependencies listed here are permissions, not requirements to link everything. Public headers live in `include/art/asset-importers/`; private code lives in `src/`. Link only public API requirements as PUBLIC; keep adapter dependencies PRIVATE. All APIs must document thread affinity and asynchronous completion. Handles borrow identity; runtime failures return Result.

## Initial delivery

Backlog: IMPORT-001. Acceptance: Representative glTF fixtures import correctly; malformed inputs and missing dependencies fail predictably.

Implementation adds this explicit target and focused tests; no C++ or build target exists in this documentation package yet.

## References

- [Project overview](../../README.md)
- [Architecture rules](../../docs/architecture/ARC-002-module-boundaries.md)
- [Decision register](../../docs/architecture/ARC-003-decisions.md)
- [Backlog](../../TASKS.md)
