# LIGHT-005 — LTC rectangular area lights

The viewer supports one-sided rectangular emitters using the GGX linearly
transformed cosine (LTC) approximation. Rectangles share the existing 64-light
budget and clustered assignment with point and spot lights. QHWI owns GPU uploads
and execution; runtime evaluation is Slang. Area-light shadows are separate work:
these emitters are unoccluded and can illuminate through geometry.

## Provenance and offline builds

The 64x64 GGX inverse-transform and amplitude/Fresnel tables are pinned to
[selfshadow/ltc_code](https://github.com/selfshadow/ltc_code/tree/31e5e96b54f98f33098f8503003119ba2231a1c6),
revision `31e5e96b54f98f33098f8503003119ba2231a1c6`. The immutable archive SHA256,
source URL and owner are recorded in `dependencies/manifest.json`; a retained
archive permits a fresh offline checkout. Snapshot version
`0.0.0+git.31e5e96b54f9` is an internal package identity, not an upstream release.
No fitter or its external dependencies are built. The generated private C++ data
header is hash checked at configuration; regenerate with
`python scripts/generate_ltc_tables.py` after reviewing a table update.

Required citation: **Real-Time Polygonal-Light Shading with Linearly Transformed
Cosines**, Eric Heitz, Jonathan Dupuy, Stephen Hill and David Neubelt, ACM
Transactions on Graphics (SIGGRAPH 2016) 35(4), 2016.
[Author project page](https://eheitzresearch.wordpress.com/415-2/).
The complete license and redistribution conditions, including the paper reference,
are retained in `dependencies/licenses/ltc.txt`, `third_party/ltc/LICENSE` and
`THIRD_PARTY_NOTICES.md`. Include these notices with binary distributions.

## Light and material contract

`LocalLightType::Rectangle` uses center `position`, perpendicular nonzero
`half_u`/`half_v`, linear RGB `color`, and `intensity` as emitted radiance.
The front/emitting side is `cross(half_u,half_v)`. Flipping a half-axis reverses
emission. Scaling scene coordinates scales both half-axes and range; rectangular
radiance stays unchanged because emitter area and squared distance scale together.
Point/spot intensity normalization remains unchanged.

The finite artist range fades using squared center distance and the same smooth
range window as local lights; it is a deliberate truncation of physical emission.
The cluster sphere radius is range plus half-diagonal, conservatively retaining
all relevant rectangle extents. Exact range and emission-sidedness checks run
before lookup/polygon integration. Overflowed cells evaluate all 64 light records.

The existing 64-byte transport is preserved: position/radius, RGB/radiance,
half-U, half-V, with rectangle tag 2 in the last float. Point/spot records keep
those previous field meanings and a zero final tag. Validation rejects degenerate
or nonperpendicular axes and nonfinite/collapsed normalization.

The LTC fit uses correlated Smith GGX, matching direct-light specular visibility.
Lookup coordinates are roughness and sqrt(1-NoV), with roughness clamped to the
existing 0.045 material minimum. Runtime constructs a stable tangent frame,
transforms rectangle corners, clips against the cosine horizon, and analytically
integrates spherical polygon edges. Diffuse uses the identity transform; specular
uses the fitted inverse transform and amplitude/Fresnel coefficients. Diffuse
reserves normal-incidence Fresnel energy and vanishes for metals. Material AO
continues to affect indirect IBL only, not direct area illumination.

## GPU bindings and ownership

No new root parameter, descriptor table or sampler is added. The immutable local
light SRV t8 holds up to 64 light records followed by 4,096 lookup records. Each
lookup record stores a float4 transform and float4 amplitude, with padding to the
existing 64-byte stride. An area-enabled buffer occupies 266,240 bytes. Point/spot
only callers retain their smaller buffer. The adapter requires valid lookup data
before accepting rectangles; renderer data crosses as borrowed neutral spans.
The renderer does not depend on the QHWI adapter and the adapter does not depend
on the renderer.

`local-lights` remains the graph-imported SRV read by cluster assignment and PBR;
only real light count is dispatched, never the lookup records. Area enable uses
the previously reserved environment-settings component in the existing 240-byte
lighting constant block. The receiver root signature stays at 64 DWORDs. Lookup
and light upload occur once; QHWI command/resource references retain storage
through queue completion. Broader shared texture/immutable-buffer budgeting
remains MEM-001 work, not a claim of this ticket.

## Viewer controls

ImGui Local lighting has an LTC area-light toggle, rectangle count and shared
local-light gain. `ART_AREA_LIGHTS=0` disables rectangles independently;
`ART_LOCAL_LIGHTS=0` disables all local types. Normal demo scenes include one
explicit warm downward rectangle in addition to the point/spot fixtures. These
are app-authored preview lights, not inferred/imported glTF lights. No visible
emitter mesh or runtime light-editing UI is implied.

## Validation and limits

Build `art_ltc_check`, `art_local_lighting_gpu_check`, and `art_viewer`:

```powershell
.\out\build\windows-gltf-qhwi\engine\renderer\Release\art_ltc_check.exe
python .\scripts\verify_ltc.py Release
python .\scripts\verify_ltc.py Debug
```

Debug and Release each pass 1,090 CPU checks. Reference checks compare the analytic approximation with independent 1024x1024
area-domain GGX quadrature over 40 dielectric/metal roughness/view combinations,
including roughness 0.045 and NoV 0.01. They also check sidedness, normalization,
invalid axes and conservative cluster bounds. The numerical acceptance limit is
30% normalized error with an explicit 0.015 absolute-radiance allowance for
low-energy cases. The measured worst case is roughness 0.7, NoV 0.01, metallic:
LTC 0.036994 versus reference 0.0268431 (absolute error 0.010151, relative 37.8%).
This is a documented fit limitation, not exact BRDF integration at grazing angles.

Hardware validation uses QHWI DirectX 12 on AMD Radeon PRO W7800; QHWI
reports driver version `9007201289044972` (2026-10-18).

The GPU suite requires 24 captures per configuration: 11 exact full-image
clustered/baseline pairs plus independent and master disable. Center pixels must
match the CPU evaluator
within three 8-bit output code values after Reinhard/sRGB. Cases include minimum
roughness, grazing normals, a clipped horizon, near-plane emitter, back emission,
finite range, and 64-area-light overflow. Every capture requires nonempty data,
shared graph execution, clean GPU validation and complete shared-buffer teardown.
Logs and captures are under `out/captures/ltc-<configuration>`. Debug/Release
pass all captures; the existing Release IBL and cascaded-shadow regression suites
also pass after the shader integration.

Real-scene validation renders Sponza with area lights off/on (different captured
images) and the complete 747-part Downtown West scene with area lights, IBL and
cascaded shadows together. Both exit cleanly with GPU validation and complete
shared-buffer teardown. These correctness runs are not performance guarantees.

The fit is a single-lobe isotropic approximation. Textured emitters, two-sided
emission, discs/lines, anisotropic materials, multiple-scattering compensation,
area visibility/shadows, automatic scene light import and general light editing
are outside this ticket. The current full-precision polygon integration and
manual table filtering favor correctness; optimization requires measured work.
