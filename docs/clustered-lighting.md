# Clustered local lighting - LIGHT-002

The viewer can now build GPU light lists through QHWI compute and consume them in
Slang PBR shading. Renderer-owned declarations are in `ClusteredLighting.hpp`.
LIGHT-002 now includes shared pass recording and shared QHWI allocation/retirement
for its two cluster lists and two lighting-constant buffers. See
[resource ownership and closure review](lighting-resource-ownership.md).
No parent renderer, memory or graph issue is marked complete by this preview.

## Resource and execution contract

The default grid has 16 screen columns, 9 rows and 24 logarithmic depth slices,
covering the active camera near plane to the viewer far plane of 20. Each cell has
one uint count followed by 16 ascending light IDs: 235,008 bytes per frame slot.
Two QHWI device-local list buffers and two 256-byte upload constant buffers are
protected by the existing frame-slot fences. Dimensions are renderer-owned,
validated (including a 64 MiB list budget), then explicitly translated by the app
to neutral adapter transport. No renderer header or SDK type crosses the adapter
boundary. The existing preview light limit remains 64.

The renderer declares imported lights/lighting constants, transient cluster storage and its
compute-write to shader-read dependency. Its compiled order is:

```text
Cluster assignment ----> PBR scene + Dear ImGui
Directional shadow ----> PBR scene + Dear ImGui
```

Renderer-owned GraphResources/GpuMemory allocate the lists through QHWI;
the shared executor binds resources,
invokes pass callbacks and derives transitions through a borrowed QHWI command
list view. The assignment pass dispatches
one thread per cell, in 64-thread groups. This is a single graphics-queue compute
pass, without async-compute scheduling or depth-prepass dependency.

For each cell the kernel constructs a conservative view-space AABB containing the
perspective cell. It tests each local light's range sphere against that AABB, with
a conservative floating-point tolerance. Spot lights use their containing range
sphere; the fragment shader retains the exact range and cone tests. False positives
cost work but preserve illumination. Transparent receivers use their own fragment
depth, so lists do not depend on opaque depth occupancy. The grid rebuilds after
camera motion and uses the current viewport/aspect after resize.

The fragment shader looks up its screen/depth cell. If count exceeds capacity it
uses the complete ascending light list. No overflow silently drops contributions.
Otherwise it evaluates ascending assigned IDs with the same LIGHT-001 BRDF and
attenuation. Unlit behavior, directional shadows and tone mapping are unchanged.
Lighting settings use a fence-protected QHWI uniform buffer: keeping all of them
as root constants would exceed this backend's 64-DWORD root-signature limit.

## Controls and measurements

ImGui Local lights exposes **GPU clustered lighting** when the renderer plan
contains assignment. `ART_CLUSTERED_LIGHTING=0` selects the full-list baseline.
The city launcher accepts `-NoClusters`; it restores caller environment settings.
Point/spot toggles and gain continue to work in either path.

QHWI timer queries and Tracy zones/plots separate **Cluster assignment**, **GPU
cluster assignment ms**, and **GPU scene and overlay ms**. Total GPU timing adds
assignment, shadows and scene/overlay. Timestamp samples are up to two frames old.
Scene timing includes all scene work and the overlay, not isolated local-light
shader instructions. Clustering can add overhead with few lights or overflowing
cells; it is not a promise of higher city FPS with only two demo lights.

## Reproduce validation

```powershell
cmake --build out/build/windows-gltf-qhwi --config Debug --target art_viewer art_clustered_lighting_check art_local_lighting_gpu_check -- /m:2
.\out\build\windows-gltf-qhwi\engine\renderer\Debug\art_clustered_lighting_check.exe
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\scripts\Test-ClusteredLighting.ps1 -Configuration Debug
```

Use Release in both commands for Release validation. GPU checks require a real
QHWI D3D12 device and Python 3 (standard library only). They are explicitly invoked,
never silently included in headless CTest. The CPU check is standalone and is also
registered as headless/unit when BUILD_TESTING is enabled. Captures/logs go under
`out/captures/clusters-Debug` or `clusters-Release`; the verifier supports Windows
PowerShell UTF-16 logs and UTF-8 logs.

Recorded on AMD Radeon PRO W7800, QHWI D3D12, driver version reported by QHWI:
9007201289044972:

- Debug and Release builds pass architecture checks.
- Both configurations pass 40,031 CPU checks: grid limits, memory budget, pass
  dependencies/resource lifetimes and randomized conservative geometry checks
  across four aspect ratios and two near planes.
- Ten baseline/clustered GPU pairs pass in each configuration with graphics
  debugging enabled and no console graphics warnings/errors: empty, point, spot,
  outside range, outside cone, near-plane intersection, range boundary, forced
  64-light overflow, sparse 16 lights and sparse 64 lights.
- Each pair matches exactly across 1,188,000 scene pixels outside the changing
  performance overlay at locked 1920x1080. The original six-mode LIGHT-001 checks
  remain available to validate light contributions separately.
- The full 747-part Downtown West city rendered with clustering and shadows at
  locked 1920x1080, exited zero and produced a visually inspected GPU capture,
  without console graphics validation warnings/errors. This was a smoke run,
  not a controlled performance comparison.
- Debug Sponza shadow readback, sun change, toggle and two resizes pass: 2,090,497
  covered shadow pixels, 2,798,680 changed samples, zero invalid depths.

Historical pre-executor Release fixture timing samples (milliseconds; GPU validation enabled):

| Fixture | Baseline scene + overlay | Cluster assignment | Clustered scene + overlay |
| --- | ---: | ---: | ---: |
| One point | 0.08120 | 0.00464 | 0.08676 |
| Sparse 16 | 0.11348 | 0.00824 | 0.08816 |
| Sparse 64 | 0.23144 | 0.01752 | 0.21160 |
| Overflow 64 | 0.29936 | 0.01212 | 0.31784 |

These are final delayed timestamp samples from short correctness fixtures, not
controlled benchmark averages, and cannot predict city-wide performance. Use the
Tracy plots for sustained comparisons with the actual light distribution.

## Remaining integration and scope

The lighting subset now uses shared recording, allocation and fence-safe retirement.
LIGHT-002 is complete for its validated 64-light raster scope. Broader RG-002 and
MEM-001 ownership remains open; see the [closure review](lighting-resource-ownership.md).

This work does not add authored glTF light import, mutable scene light snapshots,
local-light shadows, IBL or GI. The GPU assignment is a conservative O(cells *
lights) starting point; variable-length allocation, tighter spot bounds, occupancy
optimization and raising the validated light limit need separate measurements.
