# LIGHT-004 — Cascaded sun shadows

The normal viewer now uses four stable directional cascades, each 2048x2048,
in one 4096x4096 D32 QHWI atlas. Slang selects by positive camera depth,
blends adjacent cascades over an overlap band, applies 3x3 PCF, and fades the
last cascade to unshadowed at the configured shadow distance.

## Controls

The ImGui Directional lighting section exposes shadow enable, atlas caching,
caster culling, cascade debug colors, shadow distance, split lambda and blend
fraction. Sun controls and receiver depth bias remain available. Environment IBL
and point/spot lights are independent; local-light shadows are not included.

Startup environment variables:

| Variable | Default | Purpose |
| --- | --- | --- |
| `ART_CASCADED_SHADOWS` | 1 | Set 0 to compare the old single scene-fit map. |
| `ART_SHADOW_DISTANCE` | 1.5 | Shadow range in normalized scene units; maximum 20, the viewer far clip. |
| `ART_CASCADE_LAMBDA` | 0.8 | Practical split mix: 0 linear, 1 logarithmic. |
| `ART_CASCADE_BLEND` | 0.1 | Fraction of each interval used for cross-cascade blending; 0 through 0.3. |
| `ART_SHADOW_CULLING` | 1 | Conservative selection in each cascade's light-space volume. |
| `ART_SHADOW_CACHE` | 1 | Reuse a stable atlas. Set 0 to measure redraw cost. |
| `ART_CASCADE_DEBUG` | 0 | Color receiver cascade regions. |
| `ART_SUN_AZIMUTH` / `ART_SUN_ELEVATION` | 35 / 55 | Sun angles in degrees. |
| `ART_VIEWER_HIDE_UI` | 0 | Hide the overlay for full-frame regression captures. |

Use the existing `Run-DowntownWest.ps1` launcher; no new dependency or asset is
required. Shadow distance uses the same scene normalization as geometry, not meters.
The last interval fades because objects beyond that distance are intentionally
unshadowed. Debug colors identify intervals and do not replace a quality comparison.

## Stable fitting and filtering

`renderer::FitCascadedShadows` owns the API-independent policy. Splits mix uniform
and logarithmic partitions using the fixed near plane and selected shadow range.
Each interval is enclosed by a rotation-independent sphere. Light-space X/Y
centers snap to whole shadow texels, with guard space for snapping and PCF.
This avoids extent pumping under camera rotation and sub-texel translation shimmer.
The next cascade extends backward over the preceding blend interval. Light-depth
bounds include the entire non-unlit scene, including blended receivers, so a caster
outside the camera frustum is not discarded just because it is upstream.

The implementation uses the fitting, atlas and blend-band techniques described in
[Microsoft's cascade documentation](https://learn.microsoft.com/en-us/windows/win32/dxtecharts/cascaded-shadow-maps).
PCF taps clamp inside their atlas tile; no tap can read a neighboring cascade.
Opaque and alpha-cutout materials cast shadows; blended and unlit materials do not.
The shadow shader retains the material alpha texture, vertex alpha and alpha cutoff.

## Module composition, graph and lifetime

The renderer has no QHWI dependency. The app maps its cascade fit into a neutral
adapter planner callback. QHWI has a 4 MiB deferred command budget per render pass, so each cascade records a separate render pass: the first clears the atlas and the next three load it. The adapter records four viewports/scissors and
binds an active matrix for each tile. Existing `Directional shadow` and `PBR scene`
passes declare the atlas write/read through shared graph recording. On a cache hit,
the shadow callback skips clearing/drawing; graph transitions remain conservative.

No root parameter was added: cascade 0 uses the existing b1 push constants, while
cascades 1 through 3, splits and blend/debug data extend b3 to 240 bytes, inside the
already allocated 256-byte, two-slot upload buffers. The receiver root signature
still occupies exactly 64 DWORDs. The atlas payload is 64 MiB. Each frame slot has
a fenced caster-ID buffer for up to four lists; the city uses about 3.75 MiB across
both slots. Caster descriptors share material textures and have two slot variants.

Caster lists test transformed per-instance AABBs against the full light-space
orthographic volume, independently of camera visibility. Invalid bounds are
retained by the culling predicate. Empty batches are omitted. The lists are uploaded
only on a redraw, after the corresponding slot fence completes.

`ShadowAtlasCache` becomes valid only after submission, and keys all four snapped
projections, sun direction and caster revision. A changed cascade redraws the whole
atlas. Reuse is safe through ordered same-queue submission and QHWI barriers;
CPU recording does not assume the GPU has already finished. Resize/aspect and
camera changes flow through fitting; sun changes alter the key. Disabling and
re-enabling shadows can reuse an unchanged valid atlas.

The current viewer snapshots immutable draw/instance/material input at startup.
Its moving-caster self-test uploads a changed instance, updates world bounds and
bumps the caster revision. Future animation/live scene editing must use that same
invalidation path for transform, geometry, alpha-material or visibility changes;
this feature does not claim a general runtime scene mutation API.

Atlas and caster-ID allocations remain adapter-owned, with QHWI references retained
through queue completion. This does not close the broader MEM-001 texture budget
or RG-002 frame-recovery work. The shared lighting buffers retain their existing
budget and fence retirement checks.

## Validation

Build `art_viewer`, `art_cascaded_shadows_check` and
`art_local_lighting_gpu_check`, then run:

```powershell
.\out\build\windows-gltf-qhwi\engine\renderer\Release\art_cascaded_shadows_check.exe
python .\scripts\verify_cascades.py Release
python .\scripts\verify_cascades.py Debug
```

Debug and Release each pass 144,348 CPU checks and seven GPU regression captures.
Sponza Debug also passes atlas readback (10,087,035 covered texels; zero invalid depth samples), sun toggle/rotation and two verified client sizes (483x345 then 402x230). The HDR IBL reference regression passes after the shared constants expansion.

The CPU suite checks split ordering, overlap corner coverage over aspect/range/sun
variations, depth ordering, rotation-invariant projection scale and sub-texel
stability. The real-device suite compares full scene images with culling off/on and
cache off/on, verifies an offscreen caster still shadows a visible receiver,
checks partial-alpha and fully-transparent cutout shadows, and exercises cache
invalidation under camera, sun and moving-caster changes. The moving-caster case
keeps projection bounds unchanged, proving revision invalidation separately.
Every run requires nonempty image data, clean GPU validation, shared graph frames
and zero remaining shared lighting handles. Logs/captures are under
`out/captures/cascades-<configuration>`.

`ART_CASCADE_SELF_TEST=1` changes the camera at frame 12, a caster at frame 18 and
the sun at frame 24, then exits at frame 45. `ART_VIEWER_SHADOW_TEST=1` separately
validates atlas readback, sun rotation and disable/re-enable. The existing resize
self-test verifies two actual client-size changes using targets that fit the current desktop, including an aspect change. Fixture captures use actual client dimensions rather
than assuming Windows accepted the requested window size.

## Measured city evidence (2026-10-18)

On the W7800, the full 747-part city passed three GPU-validation runs with byte-for-byte
identical full-frame PPMs: no culling/no cache, culling/no cache, and culling/cache.
The Windows client was 644x461 in these runs, despite the larger requested size;
these are correctness runs, not controlled performance benchmarks.

The cached run recorded one atlas update and 108 hits. The final GPU shadow draw
measurement was 0 ms on a hit, versus 14.13 ms in the uncached/culled run and
14.89 ms in the uncached/unculled reference. Final CPU recording snapshots were
9.46 ms cached and 89.24 ms uncached/culled. These snapshots are not general FPS
guarantees: movement still requires costly atlas redraws. Conservative selection
retained 485,818 of 491,788 potential caster instances across four cascades (98.8%)
for this city camera. It is intentionally conservative, not an occlusion solution.
The fixture rejects half its potential cascade casters while retaining the
camera-offscreen shadow caster. Captures/logs are `city-csm-cached`,
`city-csm-culled` and `city-csm-reference` under `out/captures`.

## Limits

This is a four-cascade raster baseline, not virtual shadow maps or ray-traced
visibility. Cache granularity is the whole atlas; interactive movement can trigger
frequent redraws. Conservative whole-scene depth bounds and sphere fitting trade
some precision for stability and upstream-caster safety. Bias remains manually
adjustable. There is no contact-shadow pass, cascade-specific normal bias,
alpha-blend transmission or independently cached dynamic-caster overlay.
