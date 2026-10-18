# Shared QHWI lighting resource ownership

This completes the bounded ownership work agreed before HDR IBL: two cluster-list
buffers and two lighting-constant buffers now use renderer-owned GraphResources
and GpuMemory, backed by QHWI allocations. It does not migrate the entire viewer's
geometry, material textures or swapchain to shared ownership.

## Ownership and budgets

`rhi::IResourceDevice` separates resource allocation/destruction and completion
queries from command submission. Existing IDevice implementations inherit that
interface; GpuMemory now accepts the smaller interface. This lets the QHWI adapter
serve memory ownership without pretending to implement the full device API.

`renderer::LightingResources` realizes the compiled plan's transient buffers once
for each of two in-flight frame slots. It also allocates a 256-byte upload uniform
buffer per slot. The default 16 x 9 x 24 grid with capacity 16 uses 235,008 bytes per
list: 470,016 device-local bytes plus 512 upload bytes, totaling 470,528 bytes in
four allocations. Device-local and upload budgets are enforced separately. Default
session limits are 128 MiB device-local and 512 bytes upload; tests deliberately
restrict both classes. Statistics describe owned payloads, not driver VRAM usage.

The app adapts this renderer owner to a neutral resource factory. QHWI resolves
its typed generational handles to native buffers privately. The adapter neither
includes renderer/gpu-memory/render-graph headers nor links those modules. All
allocation, buffer mapping and GPU operations go through QHWI; no new SDK or
third-party dependency is introduced.

The adapter rejects factory buffers whose size, usage or memory class does not
match its renderer configuration, and rejects overlapping in-flight frame slots.
This check happens before GPU use; an injected mismatched-plan test verifies clean
unsubmitted cancellation.

The current resource-only QHWI bridge supports aligned device-local storage and
upload uniform buffers, bounded to 64 MiB per buffer. Unsupported memory/usage
combinations and texture allocation return Unsupported. The remainder of the
viewer's native resources retain their existing owners. The factory-less adapter
API remains available for existing standalone consumers; the normal viewer and
lighting GPU fixtures explicitly compose the shared owner.

## Submission and retirement

A session timeline increases once per actual graphics-queue frame submission.
Each pending serial retains the real QHWI fence for its frame slot. Completion
advances only after that fence reports successful completion, including during
resize and shutdown; frame count and elapsed time are never used as substitutes.
The frame-slot wait still protects mapping and reuse of its constants/list.

At shutdown, the owner retires all four allocations after the last submitted
serial. An initial Collect leaves them pending while completion is unobserved.
The adapter then drains actual pending fences and collects again. Logs show the
transition from pending payloads to zero live/pending bytes and zero registered
native handles. Cancel is rejected after retirement starts. Native destruction
also has a conservative deferred-reference path if a handle is explicitly
invalidated before its last tracked submission completes. Stale/foreign handles
cannot resolve after erasure or slot reuse. QHWI descriptor/command references may
keep native objects alive longer; they cannot cause premature release.

The resource session closes on both normal return and early return. A reset but
unsubmitted frame fence is never put in the pending list, avoiding a cleanup wait
on a fence that cannot signal. The resource device outlives the shared owner.
Startup failures cancel allocations that have not been submitted; partial graph
allocation cleanup uses GraphResources::Cancel. Failed backend fence completion
never advances the timeline or reports a successful clean release.

Externally synchronize these APIs. A standalone LightingResources caller must
Cancel before submission, or Retire after its last submission and Collect through
completion; its resource device must remain alive throughout. The viewer's session
guard enforces that contract.

## Reproduce validation

```powershell
cmake --build out/build/windows-gltf-qhwi --config Debug --target art_viewer art_local_lighting_gpu_check art_lighting_resources_check art_qhwi_frame_memory_check -- /m:2
.\out\build\windows-gltf-qhwi\engine\renderer\Debug\art_lighting_resources_check.exe
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\scripts\Test-LightingMemory.ps1 -Configuration Debug
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\scripts\Test-ClusteredLighting.ps1 -Configuration Debug
```

Use Release for the corresponding build. CPU ownership checks are standalone and
registered as headless CTest tests when enabled. Real-device tests remain explicit.
Memory-test processes have a 30-second limit and capture stdout/stderr separately;
expected failures must exit with the expected code and prove cleanup, with no
console graphics warnings/errors. Scripts restore the caller's environment.
Logs are under `out/captures/memory-Debug` and `memory-Release`.

Recorded evidence on AMD Radeon PRO W7800, QHWI D3D12, reported driver
9007201289044972:

- Debug/Release builds pass the original module/header architecture rules.
- 64 CPU checks pass in both configurations: distinct frame-slot allocations,
  budget limits, each of four allocation-failure stages, complete partial cleanup,
  retirement held below the completion value, completion-query failure, stale
  handles, cancellation retry, rollback failure with retained ownership, and rejection of
  cancellation after retirement.
- Existing memory tests pass 19 assertions, graph resource/submission tests pass
  36 assertions, and shared recording checks pass 53 checks.
- A real-device windowless test passes aligned/unsupported allocation checks,
  foreign timeline rejection, stale generation detection, deferred native release,
  actual fence completion and GPU transfer/readback.
- Debug/Release GPU failure cases pass: constrained upload budget fails after
  partial allocation and leaves zero native handles; recording fails after a
  submitted frame and still retires all four buffers to zero after fence drain;
  a mismatched allocation plan is rejected before use and cancels to zero.
- All ten clustered/baseline GPU image pairs pass in both configurations, matching
  1,188,000 scene pixels per pair. Verifiers now require shared allocation and full
  retirement evidence in addition to shared-executor evidence.
- Release graph/legacy image comparisons and original six-mode point/spot checks
  pass with shared resources. Debug Sponza passes shadow readback, sun changes,
  disable/re-enable and two resizes over 45 shared-graph frames, then releases all
  four allocations. Its shadow readback has zero invalid samples.

- The full 747-part Downtown West city renders 137 shared-graph frames at locked
  1920x1080 with shadows and clustering. It exits zero with zero live/pending
  lighting bytes and zero registered native handles. Its 1,188,000 scene pixels
  outside the overlay exactly match the saved pre-ownership capture. No console
  graphics warnings/errors were reported. This GPU-debugging correctness run is
  not a controlled performance benchmark.

Actual device removal/recovery has not been induced on hardware. Completion
failures are simulated in CPU tests. This remains part of the broader device-loss
contract, not a claim that all MEM-001/RG-002 acceptance is complete.

## LIGHT-002 closure review and next work

The clustered lighting feature's declared resources, shared recording, shared
allocation/retirement, overflow fallback, image comparisons, controls and timing
instrumentation are now implemented. The validated feature remains bounded to 64
local lights. Its graph/memory subset is complete; safe overlap with the remaining
parent infrastructure is recorded in TASKS.md. Parent MEM-001/RG-002 stay In Progress
for other resource classes, uploads/readbacks, full frame ownership and recovery.

The next lighting task is **LIGHT-003 HDR environment IBL**. Broader unrelated
memory/graph work is not inserted ahead of IBL. See TASKS.md's active delivery order.
