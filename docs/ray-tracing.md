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
every occupied march step; default 4 queries endpoints and interpolates visibility
between them. Larger strides reduce queries at the cost of missing thin shadows.
This does not guarantee a speedup over the shadow atlas. Atlas fog softness does
not affect RT visibility; the directional sun currently produces hard shadows.

`ART_RT_DISTANCE` (default 2) and `ART_RT_BIAS` (default 0.00001) use normalized
scene units. Global sun-shadow and fog-sun-shadow switches still apply.
`ART_RT_FORCE_UNAVAILABLE=1` exercises the explicit raster fallback.

References: [Slang inline ray query API](https://docs.shader-slang.org/en/stable/external/core-module-reference/types/rayquery-03/tracerayinline-058.html),
[DirectX ray tracing specification](https://microsoft.github.io/DirectX-Specs/d3d/Raytracing.html).

Validation in progress: Release build, 15 focused CPU regressions, and a real
W7800 mirror scene pass. The mirror capture contains reflected emissive geometry;
the IBL-only capture does not. The debug-layer shutdown leak was fixed by adopting
the initial descriptor-table reference with `Attach`, rather than adding a second
reference. Full Downtown hardware rotation and image regression evidence follows.
