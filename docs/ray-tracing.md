# Hardware ray lighting

The QHWI D3D12 viewer offers optional alpha-aware inline hardware ray queries.
All acceleration structures, buffers, pipelines and submissions use QHWI;
all shaders use Slang. Generic task and renderer modules do not depend on DXR.

Enable **Ray traced sun shadows**, **Ray traced GGX reflections**, and
**Ray traced volume shadows** in the Hardware ray tracing panel. These controls
are saved with the scene's JSON preferences. The panel reports whether hardware
rays are active or a raster fallback is being used, and the surface ray GPU cost.

For a reproducible launch without saved settings overriding environment values:

```powershell
$env:ART_SCENE_SETTINGS='0'
$env:ART_RT_SHADOWS='1'
$env:ART_RT_REFLECTIONS='1'
$env:ART_RT_VOLUME_SHADOWS='1'
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\scripts\Run-DowntownWest.ps1
```

The default AS build/metadata/scratch budget is 2048 MiB; `ART_RT_MEMORY_MB`
overrides it (16–8192). This is separate from raster textures/geometry and the
full-resolution RGBA16F ray result. Budget failure retains raster shadows and IBL.
AS allocation is lazy when any ray feature is enabled. Mesh ranges share BLAS;
TLAS contains all eligible instances, including offscreen casters. Sky proxies
and alpha-blended surfaces are excluded; alpha-mask candidates test material
alpha and cutoff. Moving/deleting an instance rebuilds TLAS after a queue drain.
Resize waits for GPU completion before rebuilding target descriptor sets.

Surface rays run after linear depth and before PBR shading as a native subpass
of the scene callback. Sun visibility is stored in alpha and reflected radiance
in RGB. The sun block moved from root constants to a fence-protected CBV to
stay within D3D12's root budget. The depth prepass retains the shared PBR shader
interface. No deferred QHWI constant packet exceeds 128 bytes.

Reflections integrate Cook–Torrance GGX with 1–8 importance-sampled directions
per pixel (`ART_RT_REFLECTION_SAMPLES`, default 2), one material-shaded scene
bounce, and environment fallback on a miss. Reflected hits include sun visibility,
diffuse IBL and emissive radiance. They replace the primary surface's specular
IBL term. `ART_RT_REFLECTION_GAIN` defaults to 1. There is no temporal denoiser,
ray-cone texture LOD, multiple scattering, local-light reflection shading or
transparent refraction yet. Rough reflections can be noisy; this is not ReSTIR.

Volume rays share the scene AS and alpha tests. `ART_RT_VOLUME_STRIDE=1` queries
every occupied march step; default 2 queries endpoints and interpolates visibility
between them. Larger strides reduce queries at the cost of missing thin shadows.
This does not guarantee a speedup over the shadow atlas. Atlas fog softness does
not affect RT visibility; the directional sun currently produces hard shadows.

`ART_RT_DISTANCE` (default 2) and `ART_RT_BIAS` (default 0.00001) use normalized
scene units. Global sun-shadow and fog-sun-shadow switches still apply.
`ART_RT_FORCE_UNAVAILABLE=1` exercises the explicit raster fallback.

References: [Slang inline ray query API](https://docs.shader-slang.org/en/stable/external/core-module-reference/types/rayquery-03/tracerayinline-058.html),
[DirectX ray tracing specification](https://microsoft.github.io/DirectX-Specs/d3d/Raytracing.html).

## Validation (2026-10-31)

Release builds without compiler/shader warnings. Fifteen focused CTests pass,
including RT preference round trips and exclusion of runtime statistics from
JSON. Fourteen real W7800/D3D12 ray fixtures pass:

- An emissive box produces 12,031 red reflection pixels in the lower-floor ROI;
  the environment-only image does not contain that reflected geometry.
- A diffuse receiver is shadowed by the box, and disabling global shadows
  removes that occlusion. Single- and double-sided front surfaces match exactly.
- Forced unavailable hardware preserves the raster image exactly.
- Two resizes and moving a caster update targets/TLAS without validation errors.
- Solid, masked and clear canopies produce ordered fog intensity
  17.65 / 152.72 / 212.54 in the central red-channel ROI. Changing leaf RGB leaves
  fog scattering identical, proving the rays use alpha visibility rather than color.
- Default stride 2 has 6.24/255 ROI mean absolute image error versus per-step rays;
  stride 4 measured 16.24/255 and was rejected as the default. For 64 occupied
  steps, stride 2 needs 33 queries rather than 64. The one-second debug runs
  measured 833 versus 1375 FPS at 640x360; these are fixture observations, not a
  city performance guarantee or a comparison against the atlas.

The existing 17 fog/god-ray, 21 sky and 9 foliage-shadow GPU regressions also pass.
All ray fixtures require an active hardware status and reject D3D12 warnings,
errors and leaked D3D12 resources. The descriptor-table shutdown leak was fixed
by adopting its initial reference with `Attach`. The sun test additionally exposed
and fixed inconsistent front-face winding in the double-sided PBR/depth paths;
the old winding flipped front-surface normals and suppressed direct lighting.

Reproduce the hardware image suite, optionally followed by the full city spin:

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\scripts\Test-RayTracing.ps1
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\scripts\Test-RayTracing.ps1 -Downtown
```

Machine-local logs and captures are under `out/captures/ray-tracing/`.
Downtown's scene uses 570 BLAS and 122,947 eligible instances; the conservative
build/metadata/scratch estimate is 1,158,862,024 bytes. The initial 1 GiB budget
correctly fell back to raster; the 2 GiB default enables the hardware path.
The earlier 18-second all-feature spin completed 22.77 radians of yaw with clean
validation and shutdown. The final build then passed a 20-second spin with SSAO,
sky, fog and all three ray features enabled: 176 frames, final yaw 24.1668 radians
(3.85 turns), exit zero, no D3D12 warnings/errors/live resources, and fully retired
shared lighting buffers. Capture/log: `out/captures/rt-downtown-final.*`.
At 640x360 this debug-layer run measured 8.75 FPS; this is not a release performance
target. Full city movement remains dominated by existing CPU
recording and cascade redraw work; enabling rays does not eliminate that cost.

## Fog orientation verification (2026-11-05)

`Test-FogOrientation.ps1` rotates the same canopy, camera and sun together by
0/90/180/270 degrees and compares GPU fog captures. The maximum channel mean
absolute difference was 0.014/255. `fog_blocker_gpu_check.py` independently
predicts the shadow of an opaque box on a thin fog sheet, for three camera
headings and three sun azimuths. All nine captures had zero disagreements away
from silhouette boundaries (27,216�33,237 pixels checked per view). Hardware ray
lighting was active and D3D12 validation was clean.

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\Test-FogOrientation.ps1
python .\tests\fog_blocker_gpu_check.py
```

These tests validate ray direction and camera reconstruction; they do not prove
that Downtown West's leaf-shaped fog artifacts are resolved. Visual filtering
and camera-motion acceptance remain separate requirements.
