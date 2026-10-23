# animation

Status: ANIM-001 CPU evaluation complete; optional GPU skinning remains ANIM-002. Layer: 4. Target: `art_animation`.

## Purpose and ownership

The module owns graphics-free animation clips, skeletal poses, blending, morph weights,
playback cancellation, previous-pose snapshots, and synchronization into `scene-core`.

## Dependency contract

Allowed direct dependencies: core, diagnostics, asset-core, scene-core, task-core.
No graphics API is included. GPU skinning belongs to the separate optional animation-render target.

## Initial delivery

`Animation.hpp` provides deterministic scalar and transform keyframe sampling, looping clips,
quaternion-safe transform interpolation, skeletal and morph tracks, pose blending, a cancellable
`Player` with previous-pose retention, and `ApplyToScene` for frame-boundary scene synchronization.
`art_animation_check` covers known-pose interpolation, looping, blending, cancellation, previous
poses, morph weights, and scene updates.

## References

- [Project overview](../../README.md)
- [Architecture rules](../../docs/architecture/ARC-002-module-boundaries.md)
- [Decision register](../../docs/architecture/ARC-003-decisions.md)
- [Backlog](../../TASKS.md)
