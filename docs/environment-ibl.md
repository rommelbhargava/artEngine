# LIGHT-003 — HDR environment IBL

The viewer now replaces its constant ambient approximation with diffuse environment
irradiance and GGX split-sum specular reflections. All device creation, uploads,
texture state transitions and drawing use QHWI; runtime shading uses Slang.

## Run and controls

The default is a generated linear HDR studio environment, with a bright warm key
and a cool sky. It is deliberately labelled procedural, not a photographic HDRI
or a reconstruction of the loaded scene. No asset download is required.

```powershell
# From D:\git\artEngine. Optional: use a Radiance RGBE latitude-longitude HDR.
$env:ART_ENVIRONMENT_PATH = 'D:\assets\environment.hdr'
$env:ART_ENVIRONMENT_EXPOSURE = '0' # stops, affects environment lighting only
$env:ART_ENVIRONMENT_ROTATION = '0' # degrees about world +Y
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\Run-DowntownWest.ps1
```

Remove `ART_ENVIRONMENT_PATH` to restore the generated studio. Set `ART_IBL=0` to
compare the previous ambient preview. ImGui has an **HDR environment IBL** section
with enable, rotation and exposure controls. Rotation is shared by diffuse and
specular lookup; radiance is multiplied by `2^exposure` before tone mapping.
The existing sun, local lights, emissive maps and unlit materials are independent.
`ART_SUN_INTENSITY=0` and `ART_AMBIENT=0` support isolated validation fixtures.

## Data and ownership

`renderer::LoadRadianceEnvironment` reads linear RGBE, preserving values above 1.
Supported files use `FORMAT=32-bit_rle_rgbe`, standard `-Y height +X width`
orientation, modern per-channel scanline RLE or raw RGBE pixels. Legacy repeat
markers, other orientations, XYZE and OpenEXR are rejected with an error. No silent
8-bit conversion or missing-file fallback occurs. Dimensions and radiance are bounded.

`renderer::BakeEnvironment` is an API-independent startup CPU bake, not per-frame
work: 64x32 cosine-weighted diffuse E/pi (256 samples), a 256x128 nine-level GGX
prefilter (256 samples per filtered texel), and a 128x128 correlated-Smith BRDF A/B
lookup (512 samples). Roughness maps linearly onto prefiltered mip index; the GGX
alpha parameter is roughness squared. The equations follow the standard split-sum
IBL approach described in [Filament's lighting documentation](https://google.github.io/filament/main/filament.html).
The correlated-Smith visibility matches the direct-light BRDF. Diffuse reserves
Fresnel energy; material AO affects indirect lighting, never direct lighting.

The app composes renderer-owned images with a borrowed adapter transport. The
renderer has no QHWI dependency, and the adapter has no renderer dependency.
The adapter uploads three immutable RGBA32F textures once; specular mips contain
filtered radiance, not ordinary box-filtered material mips. The graph imports
`environment-diffuse`, `environment-specular`, and `environment-brdf`, declares
PBR reads, and records their QHWI sample transitions through the shared executor.
Uploads finish before frame graph recording; startup CPU baking/upload are not
represented as per-frame GPU compute passes. The adapter retains textures through
queue completion, including resize and failure teardown. Texture payload is about
1 MiB, outside the existing four-buffer lighting allocation budget.

The D3D12 receiver root layout now uses its 64-DWORD budget exactly: 48 push-constant
DWORDs, 14 descriptor tables, and a two-DWORD constant-buffer root descriptor.
Environment settings extend the already allocated, fence-protected b3 upload
constants from 48 to 64 bytes. LIGHT-004 then extends this shared block to 240 bytes for cascade data, still within the 256-byte allocation. Future bindings
must reorganize this layout rather than appending another root parameter.

## Validation

Build `art_environment_check`, `art_local_lighting_gpu_check`, and `art_viewer`
in `out/build/windows-gltf-qhwi`, then run:

```powershell
.\out\build\windows-gltf-qhwi\engine\renderer\Release\art_environment_check.exe
python .\scripts\verify_ibl.py Release
python .\scripts\verify_ibl.py Debug
```

The CPU check validates HDR RLE decoding/rejection, constant radiance energy,
invalid input and independent hemisphere quadrature against the BRDF LUT.
Thirteen GPU captures per configuration check dielectric/metal materials at roughness 0.2/0.5/0.9 against
independent angular integration (three 8-bit code-value tolerance after existing
Reinhard/sRGB output), plus nonconstant-environment roughness filtering, disable, +1 EV, +/-90 degree rotation and loading
an actual radiance-4 RGBE file. The test requires real shared graph frames, clean
GPU validation and zero remaining shared lighting handles. Captures/logs go to
`out/captures/ibl-<configuration>`; scene smoke captures are `sponza-ibl` and
`city-ibl`. These are correctness runs, not controlled performance benchmarks.

## Current limits

This is distant, unoccluded environment light. Interior leakage remains possible;
material AO alone cannot supply visibility or bounced light. No local reflection
probes, parallax correction, DDGI, specular occlusion or multiple-scattering energy
compensation is claimed. The imported city sky geometry remains independent of
IBL rotation/exposure; there is no synchronized HDR sky background pass yet.
The modest latitude-longitude prefilter can blur very sharp highlights and has
polar distortion. Baking is synchronous at startup with no persistent disk cache;
environment file changes require restarting the viewer. GPU baking, caching and
higher-quality assets can improve iteration and quality without changing this API.
