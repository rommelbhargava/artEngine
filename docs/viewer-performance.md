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
has no fixed sleep; minimized windows pause. VSync is off by default after the presentation fix below.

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
Set them to request a specific initial client size. `ART_VSYNC=1` enables refresh-synchronized presentation; the default `ART_VSYNC=0` disables vsync
for uncapped throughput measurement. Release graphics validation is off unless
`ART_GPU_DEBUG` is set; Debug always enables it. Both build modes use QHWI.


## Uncapped presentation and command reuse

The vendored QHWI D3D12 presentImage implementation hardcoded Present(1, 0),
ignoring SwapchainDesc.vsync. It now stores the requested setting and presents at
interval zero with tearing when allowed and windowed, or interval one for VSync.
The viewer defaults to uncapped; ART_VSYNC=1 opts in to refresh synchronization.
The ImGui panel and launch log state the selected mode.

The viewer also now reuses two command lists/allocators after their slot fences
complete and reclaims completed queue references every frame. Previously it
created a new allocator each frame while queue references accumulated until
resize/shutdown. That caused allocation growth and severe stalls when uncapped.

Same 1920x1080 Sponza interior, Release, shadows and ImGui enabled, 10-second runs:

| State | Frames | Seconds | FPS |
|---|---:|---:|---:|
| Backend ignored VSync-off | 598 | 10.0406 | 59.56 |
| VSync fixed, allocator accumulation remained | 1138 | 9.99706 | 113.83 |
| VSync fixed, bounded allocator reuse/reclamation | 19198 | 9.97769 | 1924.09 |

All three exited zero. Final sample: CPU record 0.2425 ms, fence wait 0.1869 ms,
GPU render 0.4008 ms. These are short smoke measurements, not percentile benchmarks.
An explicit VSync-on graphics-debug run also passed shadow readback and two resizes.
Earlier uncapped instructions did not take effect on D3D12 before this fix.

## City camera culling

The multipart city now uses conservative per-instance CPU frustum culling and a
QHWI-uploaded visible-ID list in Slang. A fixed 1920x1080, shadow-enabled W7800
Release comparison improved from 38.02 to 54.27 FPS. See
[Downtown West validation](downtownwest.md#camera-visibility) for counts, camera
locks, capture equivalence and the remaining shadow-work bottleneck. The ImGui
checkbox permits live comparison; this does not complete PERF-001.
