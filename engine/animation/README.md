# animation

Status: Initial CPU sampler implemented. Layer: 4. Target: `art_animation`.

## Purpose and ownership

Clips, skeletal poses, blending, morph weights and previous-frame transform data.

System owns playback state and poses; consumers read snapshots at frame boundaries.

## Dependency contract

Allowed direct dependencies: core, diagnostics, asset-core, scene-core, task-core.

Base target has no graphics API. GPU skinning belongs to a separate optional animation-render target depending on RHI/render-graph.

Dependencies listed here are permissions, not requirements to link everything. Public headers live in `include/art/animation/`; private code lives in `src/`. Link only public API requirements as PUBLIC; keep adapter dependencies PRIVATE. All APIs must document thread affinity and asynchronous completion. Handles borrow identity; runtime failures return Result.

## Initial delivery

Backlog: ANIM-001, ANIM-002. Acceptance: CPU evaluation passes known-pose tests; optional skinning matches a reference and preserves previous transforms.

`Animation.hpp` provides deterministic linear keyframe sampling and looping
playback state. Skeletal blending, morph targets and GPU skinning remain follow-up work.

## References

- [Project overview](../../README.md)
- [Architecture rules](../../docs/architecture/ARC-002-module-boundaries.md)
- [Decision register](../../docs/architecture/ARC-003-decisions.md)
- [Backlog](../../TASKS.md)
