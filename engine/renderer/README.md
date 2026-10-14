# renderer

Status: Planned implementation. Layer: 5. Proposed target: `art_renderer`.

## Purpose and ownership

Render-scene synchronization and composable PBR, depth, lighting, shadow, AO and tone-mapping features.

Renderer owns render-scene caches and feature instances; infrastructure is injected and owned by runtime.

## Dependency contract

Allowed direct dependencies: core, diagnostics, asset-core, scene-core, rhi, gpu-memory, render-graph, engine-command.

No MCP, editor or QHWI; use graph synchronization and logical feature outputs. Optional animation/neural interfaces require explicit links.

Dependencies listed here are permissions, not requirements to link everything. Public headers live in `include/art/renderer/`; private code lives in `src/`. Link only public API requirements as PUBLIC; keep adapter dependencies PRIVATE. All APIs must document thread affinity and asynchronous completion. Handles borrow identity; runtime failures return Result.

## Initial delivery

Backlog: REN-001, REN-002, REN-003. Acceptance: glTF PBR scene renders; AO Off/SSAO/GTAO switch without restart; logical outputs remain valid.

ARC-004 supplies an INTERFACE scaffold target and public/private directory layout. Functional C++ implementations and focused behavioral tests remain pending under the tickets above.

## References

- [Project overview](../../README.md)
- [Architecture rules](../../docs/architecture/ARC-002-module-boundaries.md)
- [Decision register](../../docs/architecture/ARC-003-decisions.md)
- [Backlog](../../TASKS.md)
