# Directional lighting and shadows

The viewer now uses a world-space sun, a scene-fit 2048 x 2048 D32 shadow map,
alpha-cutout shadow casters and 3 x 3 percentage-closer filtering. The sun stays
fixed in the world when the camera turns. The ImGui Directional lighting section
controls azimuth, elevation, intensity, ambient preview, bias and shadow enable.
Alpha-blended surfaces receive shadows but do not cast opaque silhouettes.

## Architecture and lifetime

The renderer owns BuildDirectionalLightingPlan. It declares a shadow depth write,
then a PBR shader read, color write and scene depth write. The graph compiler
orders the shadow pass before the receiver pass. The application translates that
plan into plain pass identifiers; the QHWI adapter has no dependency on renderer
or render-graph. Texture ownership and GPU barrier execution remain in QHWI.
This is an imported-texture schedule for this viewer, not a completed general
texture graph executor.

All graphics commands use QHWI and both shaders use Slang. Shadow casters have
their own descriptor layout, avoiding binding the depth target as a sampled
texture during the depth write. The scene-fit map is stable under camera motion.
It deliberately does not implement cascades or moving-scene cache invalidation.

D32 depth-attachment and sampled-view support are checked before allocation.
Unsupported hardware reports a clear failure for this shadow-enabled viewer.
The vendored QHWI D3D12 backend has two local fixes: sampled D32 allocates an
R32 typeless resource with D32 DSV / R32 SRV views, and its sampled capability
check queries the compatible R32 view. The public QHWI texture contract is unchanged.

## Profiling

The overlay displays a separate directional shadow GPU timestamp. Tracy records
the Record directional shadow CPU scope, Directional shadow GPU zone and GPU
directional shadow ms plot. QHWI timer queries do not nest: the shadow interval
and scene/overlay interval are measured separately, then summed for GPU render.
Completed frame fences protect query reads and buffer reuse.

## Reproduce

Use the Release build described in [viewer profiling](viewer-profiling.md).
Optional environment settings, in PowerShell:

```powershell
$env:ART_VIEWER_CAMERA = '-0.35,-0.12,0,90,0'
$env:ART_SHADOWS = '1'
$env:ART_VIEWER_CAPTURE = 'D:\git\artEngine\out\captures\sponza.ppm'
```

Camera values are normalized scene position XYZ followed by yaw/pitch in degrees.
The example is a Sponza interior view. Unset the variable to use the normal
starting pose. R restores the configured starting pose.

ART_SHADOWS=0 starts without the shadow pass; ImGui can enable it during the run.
ART_VIEWER_CAPTURE optionally reads back the sixth rendered frame and writes a
binary RGB PPM after GPU completion. Create the parent directory first. Captures
include ImGui and are local artifacts, not source-controlled scene assets.

For the GPU regression, set ART_VIEWER_SHADOW_TEST=1 and a duration of at least
5000 ms. It rotates the sun, disables/re-enables shadows, reads back two maps,
checks finite [0,1] depths, geometry coverage and changed depths, then exits
after 45 presented frames. ART_VIEWER_RESIZE_TEST=1 combines two window resizes.
Unset diagnostic variables before normal interactive use.

## Evidence and limits

Debug and Release builds, camera pose checks, shadow math checks and lighting
graph checks pass. Math checks cover bounds containment, overhead sun, degenerate
bounds and depth ordering. GPU checks with the graphics debug layer pass for
Sponza, including two resizes and shadow toggling. On/off interior captures
differ at 354,903 scene pixels outside the overlay (RGB threshold >3).
The GPU frame capture was visually inspected for scene and control layout.

On the Radeon PRO W7800, a 10-second Release interior run at 1920 x 1080 with
graphics debugging and connected Tracy averaged 58.60 FPS and exited zero.
The last sample reported about 0.070 ms shadow GPU time and 0.424 ms total GPU
render time. This is a bounded smoke run, not a benchmark. The local capture
out/profiles/directional-shadow.tracy contains 188 frame events and 123,205 zones
over 6.09 seconds.

An earlier extended interactive run exited unexpectedly; long-duration and
background/fullscreen coexistence stability are not established by these bounded
tests and remain viewer validation work.

REN-002 remains In Progress: point/spot lights, cascaded directional shadows and
reference-tested image-based lighting are still open. The ambient term is a
preview approximation. No bounced lighting is provided; sheltered interiors can
look dark until environment lighting is added.
