# asset-core

Status: Planned implementation. Layer: 1. Proposed target: `art_asset_core`.

## Purpose and ownership

CPU asset identifiers, metadata, dependencies, loading/import state and mesh, texture, material, animation and scene data.

AssetRegistry owns metadata and asset payloads; asset handles do not imply GPU residency.

## Dependency contract

Allowed direct dependencies: core, diagnostics.

No GPU objects, renderer, RHI, render-graph or QHWI dependency.

Dependencies listed here are permissions, not requirements to link everything. Public headers live in `include/art/asset-core/`; private code lives in `src/`. Link only public API requirements as PUBLIC; keep adapter dependencies PRIVATE. All APIs must document thread affinity and asynchronous completion. Handles borrow identity; runtime failures return Result.

## Initial delivery

Backlog: ASSET-001. Acceptance: Headless asset inspection works; dependency cycles and missing assets report structured errors.

ARC-004 supplies an INTERFACE scaffold target and public/private directory layout. Functional C++ implementations and focused behavioral tests remain pending under the tickets above.

## References

- [Project overview](../../README.md)
- [Architecture rules](../../docs/architecture/ARC-002-module-boundaries.md)
- [Decision register](../../docs/architecture/ARC-003-decisions.md)
- [Backlog](../../TASKS.md)
