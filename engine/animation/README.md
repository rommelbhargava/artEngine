# animation

Status: ANIM-001 CPU sampling slice implemented; scene pose integration remains open. Layer: 4. Target: `art_animation`.

## Purpose and ownership

Clips, skeletal poses, blending, morph weights and previous-frame transform data.

System owns playback state and poses; consumers read snapshots at frame boundaries.

## Dependency contract

Allowed direct dependencies: core, diagnostics, asset-core, scene-core, task-core.

Base target has no graphics API. GPU skinning belongs to a separate optional animation-render target depending on RHI/render-graph.

Dependencies listed here are permissions, not requirements to link everything. Public headers live in `include/art/animation/`; private code lives in `src/`. Link only public API requirements as PUBLIC; keep adapter dependencies PRIVATE. All APIs must document thread affinity and asynchronous completion. Handles borrow identity; runtime failures return Result.

## Initial delivery

`art_animation_check` validates deterministic linear sampling and looping playback. Skeletal blending, morph targets, scene synchronization and optional GPU skinning remain follow-up work.

`Animation.hpp` provides deterministic linear keyframe sampling and looping
playback state. Skeletal blending, morph targets and GPU skinning remain follow-up work.

## References

- [Project overview](../../README.md)
- [Architecture rules](../../docs/architecture/ARC-002-module-boundaries.md)
- [Decision register](../../docs/architecture/ARC-003-decisions.md)
- [Backlog](../../TASKS.md)
