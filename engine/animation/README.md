# animation

Status: Planned implementation. Layer: 4. Proposed target: `art_animation`.

## Purpose and ownership

Clips, skeletal poses, blending, morph weights and previous-frame transform data.

System owns playback state and poses; consumers read snapshots at frame boundaries.

## Dependency contract

Allowed direct dependencies: core, diagnostics, asset-core, scene-core, task-core.

Base target has no graphics API. GPU skinning belongs to a separate optional animation-render target depending on RHI/render-graph.

Dependencies listed here are permissions, not requirements to link everything. Public headers live in `include/art/animation/`; private code lives in `src/`. Link only public API requirements as PUBLIC; keep adapter dependencies PRIVATE. All APIs must document thread affinity and asynchronous completion. Handles borrow identity; runtime failures return Result.

## Initial delivery

Backlog: ANIM-001, ANIM-002. Acceptance: CPU evaluation passes known-pose tests; optional skinning matches a reference and preserves previous transforms.

ARC-004 supplies an INTERFACE scaffold target and public/private directory layout. Functional C++ implementations and focused behavioral tests remain pending under the tickets above.

## References

- [Project overview](../../README.md)
- [Architecture rules](../../docs/architecture/ARC-002-module-boundaries.md)
- [Decision register](../../docs/architecture/ARC-003-decisions.md)
- [Backlog](../../TASKS.md)
