# Viewer resolution and frame-loop validation

Recorded 2026-10-17 on Windows, AMD Radeon PRO W7800 (`0x745e`), driver
`9007201289044972`, using the supplied external Sponza glTF. Scene: 103 draw
ranges, 192,496 vertices, 786,801 indices, 72 material textures including defaults.

## Changes

The viewer is per-monitor DPI aware and starts maximized by default. Swapchain,
depth texture, viewport, aspect ratio and scissor follow the physical client size.
The live client rectangle is checked because Win32 resize messages can be sent
synchronously instead of appearing in the posted message queue. Texture filtering
uses up to 16x anisotropy, bounded by the QHWI-reported device limit.

Geometry uploads once. The Slang vertex shader applies camera transforms from
64-byte root constants each frame. Transparent-sort centroids are computed once;
frames sort only the draw ranges. Two command-list/fence slots bound outstanding
work and retain each command list until its fence completes. Queue-wide idle
waits are limited to initialization, resize and shutdown. The active frame loop
has no fixed sleep; minimized windows pause. Vsync is on by default.

The title reports physical client resolution, recent presented-frame throughput
and average frame time. These are whole-frame timings, not GPU timestamp timings.

## Short measurements

| Configuration | Viewport | Frames | Seconds | FPS |
|---|---|---:|---:|---:|
| Previous CPU projection/upload path, Debug | 960x540 | 47 | 3.03975 | 15.4618 |
| GPU camera path, Debug | 960x540 | 165 | 2.96895 | 55.5752 |
| GPU camera path, Release, native maximized | 3840x2054 | 242 | 4.04229 | 59.8670 |
| Final Release with anisotropy and GPU debug validation | 3840x2054 | 242 | 4.03180 | 60.0228 |

Vsync was enabled. Upload/shader/texture preparation is excluded. All runs exited
successfully. Updated Debug and explicit GPU-debug Release runs had no console
validation warnings. The window/DPI changes mean the earlier window presentation
is not identical to the corrected physical-client presentation. These short
static-camera samples establish the bottleneck fix; they do not fulfill the
longer repeatable, camera-path, transfer-inclusive PERF-001 benchmark requirement.
Interactive resize/DPI transition and visual clarity still need hands-on review.
The camera controller regression checks continue to pass.

## Run

```powershell
cmake --build out/build/windows-gltf-qhwi --config Release --target art_viewer -- /m:2
$env:ART_SCENE_PATH='D:\git\engine\assets\sponza\glTF\Sponza.gltf'
$env:ART_VIEWER_DURATION_MS='600000'
.\out\build\windows-gltf-qhwi\apps\viewer\Release\art_viewer.exe
```

Unset `ART_VIEWER_WIDTH` and `ART_VIEWER_HEIGHT` for maximized native resolution.
Set them to request a specific initial client size. `ART_VSYNC=0` disables vsync
for uncapped throughput measurement. Release graphics validation is off unless
`ART_GPU_DEBUG` is set; Debug always enables it. Both build modes use QHWI.
