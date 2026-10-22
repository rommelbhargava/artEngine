# QHWI capabilities — QHWI-002 prerequisite for LIGHT-006

The viewer exposes a windowless device report and **GPU capabilities** in ImGui.
Native support, executed checks, shared RHI APIs and viewer features are separate.
Native ray support does not enable DDGI.

```powershell
cmake --build out/build/windows-gltf-qhwi --config Release --target art_viewer
.\out\build\windows-gltf-qhwi\apps\viewer\Release\art_viewer.exe --capabilities out/capabilities.json
```

This command creates a real QHWI D3D12 device and queue, queries features, limits
and six formats, executes a tiny compute/readback probe, writes JSON, then tears
down. It returns before scene loading or environment baking. Retain QHWI's console
log with the JSON for adapter/driver identity. Unknown dedicated memory is `null`.
Invalid arguments return 2; device or report-write failure returns 1.

## Local QHWI query corrections

The vendored D3D12 query previously equated texture existence with storage-image
support, incorrectly including D32. Storage writes now require a typed UAV and
typed stores. Shader-readable usage includes `SHADER_LOAD`, rather than only
`SHADER_SAMPLE`, so integer SRVs are recognized. Separate Sample/Gather flags
preserve operation-specific evidence. These additional flags currently describe
the D3D12 backend. Storage writes do not promise UAV reads or atomics.

Changes are confined to QHWI's D3D12 query and format enum; artEngine queries it
through QHWI and adds no direct native graphics path. They are local integration
patches to the pinned source, alongside existing D32-compatible SRV support.

The driver reports no native R32Uint Sample/Gather flag. Microsoft also lists those
operations as unavailable in its [feature-level format table](https://learn.microsoft.com/en-us/windows/win32/direct3ddxgi/hardware-support-for-direct3d-12-0-formats#dxgi_format_r32_uintfcs-42).
Nevertheless, the compiled upstream XeGTAO denoiser uses integer Gather in DXIL,
and the W7800 executes it correctly. We preserve the raw reported flag and verify
execution separately: initialize a 4x4 R32Uint texture with 0..15, Gather at its
center, write four results, then fence-wait and read back exactly `{9,10,6,5}`.
The probe runs once per device startup, not per frame, and supplies execution
evidence without rewriting the original XeGTAO kernel or falsifying driver flags.

The shared depth gate requires D32 attachment and R32Float color/read support.
XeGTAO additionally requires graphics compute, shader reads/storage writes for
R32Float/R32Uint/R8Unorm/RGBA32Float, float-depth Sample/Gather, edge Gather, and
reported integer Gather or the successful execution probe; a failed execution test
always overrides a positive reported flag. The viewer and
report use identical predicates. The current viewer initializes AO pipelines at
startup for all selectable modes; unmet requirements fail explicitly.

## Recorded W7800 evidence (2026-10-21)

QHWI D3D12, AMD Radeon PRO W7800, driver `9007201289044972`:

| Item | Result |
|---|---|
| Compute on graphics queue | Supported |
| Native ray queries / pipelines | Supported / supported |
| Native mesh shaders / shader FP16 | Supported / supported |
| Maximum 2D texture dimension | 16,384 |
| D32 storage writes | Unsupported |
| R32Uint shader reads / storage writes | Supported / supported |
| R32Uint reported Sample / Gather | Unsupported / unsupported |
| Integer Gather execution/readback | Passed |
| Shared depth / XeGTAO prerequisites | Supported / supported |
| Shared RHI textures / ray-query API | Not implemented |
| Executable DDGI / streamed probes | Not implemented |

IBL remains the diffuse fallback. LIGHT-006 stays Backlog pending acceleration
structure/ray execution integration, STREAM-001 probe residency, moving-light/
occluder fixtures, leak controls and reference/performance evidence. The native
ray flags are queries only; no ray execution is claimed. QHWI-002 remains In
Progress for its broader hardware/adoption gate.

## Reproduce

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File scripts/Test-QhwiCapabilities.ps1 -Configuration Debug
powershell -NoProfile -ExecutionPolicy Bypass -File scripts/Test-QhwiCapabilities.ps1 -Configuration Release
```

Both configurations run 23 capability contract checks and the real-device probe.
Contracts reject absent reads/writes, attachments, required Sample/Gather and
graphics/compute support; native RT cannot advertise DDGI. JSON escaping and
unknown memory are checked. Invalid scene/HDR paths prove the diagnostic command
bypasses asset work. Reports are parsed, and D3D12 warnings/errors fail validation.
Release corner/plane/flight AO regressions and the existing 83-test engine suite
also pass. Generated hardware reports/logs live under `out/`.
