# viewer

Status: APP-001 in progress. Layer: 7. Target: `art_viewer`.

## Purpose and ownership

Minimal launch/import/camera/render application for the MVP.

Viewer owns runtime/window lifetime; runtime drains work before window/device destruction.

## Dependency contract

Allowed direct dependencies: engine-runtime, engine-command; selected backend adapter at composition root.

Keep engine policy in libraries; no direct QHWI calls outside backend construction.

Dependencies listed here are permissions, not requirements to link everything. Public headers live in `include/art/viewer/`; private code lives in `src/`. Link only public API requirements as PUBLIC; keep adapter dependencies PRIVATE. All APIs must document thread affinity and asynchronous completion. Handles borrow identity; runtime failures return Result.

## Initial delivery

Backlog: APP-001. Acceptance: Import and view a glTF scene; capture frames; resize/close safely.

The Windows viewer imports glTF and presents through QHWI with Slang PBR materials.
The runtime composition, capture contract and complete APP-001 gate remain open.

## Fly-camera controls

Click the viewer to focus it. Movement is relative to the view direction.

| Input | Action |
|---|---|
| Hold right mouse + move | Look using relative raw mouse input |
| W / S | Fly forward / backward |
| A / D | Strafe left / right |
| Q / E | Move down / up in world space |
| Shift | 4x speed boost |
| Ctrl | 0.2x precision speed |
| Mouse wheel | Increase / decrease speed (1.2x per notch) |
| Arrow keys | Keyboard look |
| R | Reset camera pose and speed |
| Escape | Release mouse capture |

Movement uses exponential acceleration/deceleration; mouse look uses short
exponential smoothing. Diagonal input is normalized, and mouse deltas are not
scaled by frame time. A high-resolution clock drives the controller. Raw mouse
counts bypass Windows pointer acceleration. Pitch is limited to 89 degrees.

Capture hides/confines the pointer only while RMB is held. Release, focus loss,
minimize, Escape and close restore normal pointer behavior. Focus loss clears
held keys and pending mouse input and stops movement immediately. Bindings and
sensitivity/smoothing defaults are centralized in the private camera input
component; a settings UI is not yet present.

`art_qhwi_camera_check` verifies controller behavior at 30/240 FPS, equal diagonal
speed, acceleration/deceleration, mouse mapping, pitch, focus/reset, key mapping,
autorepeat handling and speed modifiers. A Sponza hardware smoke run verifies
that input registration and the PBR rendering loop start and exit successfully.
Interactive mouse capture/Alt-Tab feel still needs hands-on evaluation.

## Runtime scene editing

With the Dear ImGui overlay enabled, left-click a visible object outside the
overlay to select its glTF instance. The **Scene editing** panel exposes its
world-space position and a **Delete selected** button; the `Delete` key provides
the same removal action when the overlay does not own keyboard focus. Moving an
instance updates its GPU transform, bounds and directional-shadow invalidation.
Deletion excludes the instance from camera and shadow culling. These are
session-only edits: they never write to the source glTF.

The selected instance receives a warm rim and tint in the PBR pass. The marker
uses its global instance ID, so it remains correct when many scene objects share
one mesh and material.

## References

- [Project overview](../../README.md)
- [Architecture rules](../../docs/architecture/ARC-002-module-boundaries.md)
- [Decision register](../../docs/architecture/ARC-003-decisions.md)
- [Backlog](../../TASKS.md)

## Resolution and performance

Use the Release viewer for interactive performance. It now starts maximized with
per-monitor DPI awareness and renders at the physical client resolution. The title
shows resolution, FPS and average frame time. Slang transforms static geometry on
the GPU from 64 bytes of camera constants per frame; two fence-protected frame
slots replace per-frame queue-idle waits. Filtering uses supported anisotropy.
See [measured validation](../../docs/viewer-performance.md) for results and launch
settings. `ART_VIEWER_WIDTH`/`ART_VIEWER_HEIGHT` override the initial client size;
Presentation defaults to uncapped; `ART_VSYNC=1` opts into VSync. The overlay reports the selected mode.

## Performance overlay and Tracy

Dear ImGui now displays frame history, CPU recording/wait/present timings, GPU
timestamps, scene counts and payload estimates. The renderer uses QHWI and Slang.
See [profiling instructions](../../docs/viewer-profiling.md) for Tracy connection,
capture commands, configuration and measured validation.

## Directional lighting

The viewer now has world-space sun controls, filtered directional shadows and
per-pass Tracy timing. See [lighting implementation and verification](../../docs/viewer-lighting.md).
REN-002 remains open for broader integration. Point/spot lights, clustered assignment, HDR IBL and cascaded shadows are delivered as LIGHT-001 through LIGHT-004.

## Multipart glTF scenes

The complete Downtown West directory can now be loaded with retained node
instances and shared geometry/material resources. See
[city launch and validation](../../docs/downtownwest.md).

HDR environment lighting is enabled by default with a generated studio map. Set `ART_ENVIRONMENT_PATH` to a Radiance `.hdr` file; use the ImGui HDR environment IBL controls for rotation and exposure. See [environment lighting](../../docs/environment-ibl.md).

The sun now uses four stable cascades with conservative caster culling and a reusable atlas cache. See [controls and validation](../../docs/cascaded-shadows.md).

The **Fog volumes** panel adds placeable cubes with position, size, density and
color controls. Ray-marched sun scattering samples the cascaded atlas for god
rays. See [fog controls, limits and GPU tests](../../docs/fog-volumes.md).

The **Atmosphere and volumetric sky** panel controls sun-driven atmospheric
scattering and ray-marched, self-shadowed clouds with wind. Named imported sky
spheres can be replaced reversibly. See [sky controls and tests](../../docs/volumetric-sky.md),
or launch `scripts/Run-SkyDemo.ps1` for a generated scene.

Lighting, sky, AO, fog cubes and camera preferences now autosave per scene and
reload on the next launch. The **Scene settings** panel shows the JSON path and
save status. See [scene settings](../../docs/scene-settings.md).

One app-authored rectangular emitter now demonstrates LTC lighting through QHWI/Slang and the existing clustered path. ImGui Local lighting exposes an area-light toggle; `ART_AREA_LIGHTS=0` disables it independently. See [LTC controls and validation](../../docs/ltc-area-lights.md). Area-light shadows remain separate work.
