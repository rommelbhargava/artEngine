# QHWI-001 — Qualcomm Hardware Interface assessment

Assessed 2026-10-15. This is a source and adoption assessment, not a claim that QHWI has been built, integrated, or validated on artEngine hardware.

## Candidate identity

| Item | Recorded candidate |
|---|---|
| Authoritative source | [Qualcomm Technologies' `qualcomm/qhwi`](https://github.com/qualcomm/qhwi) |
| Candidate upstream revision | `12b5d8d46b1e126439f4baa6588a8ff7fc1c4aba` (`main` resolved 2026-10-15) |
| Upstream project version | `1.0.0` from its root CMake project declaration |
| License | BSD-3-Clause-Clear, stated by upstream and in its LICENSE.txt |
| Required in-tree dependency | Qualcomm `qre`, upstream `main` resolved to `405fe84d9ad71642052ffb985ef7a92b9bb661e2`; its license and exact archive must be independently recorded before use |
| Public artEngine exposure | None. QHWI stays a private implementation detail of `art_qhwi_adapter`. |

The resolved commits are source identities for this assessment, not adopted dependency entries. No QHWI archive, QRE archive, shader tool, SDK package, source code, or license text is in the artEngine dependency manifest yet. Do not build from a moving `main` ref; QHWI-002 must use immutable archive hashes and retained notices.

## Upstream suitability and constraints

Upstream describes QHWI as a C++20 abstraction over Vulkan and DirectX 12. Its documented Windows requirements are CMake 3.26.1+, Visual Studio 2019+ and Vulkan SDK 1.3.239+ when Vulkan is enabled. Our Windows x64/MSVC 19.37/CMake 3.31.2 baseline is therefore in range for the D3D12-first evaluation; no Vulkan SDK is presently required for that narrow gate.

Windows exposes D3D12 and Vulkan options, enabled by default upstream. Linux and Android expose Vulkan; its Linux window system is selectable between Xlib, XCB and Wayland. QHWI's own automated CI builds supported platforms but does not run its GPU tests because it lacks GPU runners. artEngine must therefore record hardware, driver, backend and executed checks itself.

The source is **conditionally suitable for the QHWI-002 evaluation**, not accepted as a permanent dependency. Two issues block direct inclusion:

- QHWI's root CMake uses `FetchContent`; its build helpers can download DXC, D3D12/Agility and PIX artifacts. QHWI's default `QHWI_DOWNLOAD_DXC` is on.
- Its source tree relies on QRE and several submodules. Optional examples/tests add GLFW, shaders and possibly other tooling. These must never fetch transitively inside artEngine's configure/build path.

The adapter may only proceed after an offline integration patch or wrapper has disabled every upstream fetch and explicitly supplied each retained, hash-pinned source/archive. A configuration that silently downloads or relies on an unpinned system package fails the gate.

## Capability assessment

| artEngine M2 requirement | Upstream indication | QHWI-002 proof required | Gate |
|---|---|---|---|
| Device, graphics queue and feature query | Devices, queues and feature query documented | Enumerate/select device; expose `Capabilities`; prove unavailable queues return `Unsupported` | Required |
| Buffer/texture creation and upload/readback | Resource and rendering support documented | Create typed resources; write/read a deterministic payload; validate lifetime after fence | Required |
| Command recording, barriers and submission | Explicit/automatic barriers documented | Record explicit buffer/texture transition plus copy; verify in-order queue fence values | Required |
| Synchronization and deferred retirement | GPU queues and explicit barriers documented | Submit/wait/poll; destroy public handle before fence completion; prove native retirement after completion | Required |
| Shader and graphics pipeline | Graphics/compute pipelines documented | Compile/pin shader tooling offline; create pipeline; return useful errors on compilation/device failures | Required |
| Presentation, resize, teardown | Swapchains and window creation documented | Render a triangle, present, resize, recreate, then clean teardown without validation errors | Required |
| D3D12 Windows backend | Available and enabled by default on Windows | Windows x64 D3D12 is the first evaluated backend | Required for initial adoption |
| Vulkan | Available on Windows/Linux/Android | Evaluate only after D3D12 gate; record SDK, loader and driver | Deferred/optional |
| Profiling, ray tracing, mesh shaders, QCOM extensions, VR, compressed storage | Advertised upstream features | Keep disabled unless a separate ticket records capability and dependency evidence | Out of scope |

“Documented” is not a pass. Each required row needs an artEngine executable test with fixed inputs, result/error capture, driver/backend versions and no skipped checks. Hardware-specific features must never become baseline capabilities merely because the QHWI API names them.

## QHWI-002 execution plan

1. Obtain the candidate and all required submodule commits as immutable archives. Inspect every retained license and transitive build path.
2. Add one manifest entry per shipped archive, exact SHA-256, notices, ownership and update policy. Preserve the required upstream license texts. Keep QHWI, QRE and tools private to the adapter.
3. Create an integration wrapper that defaults to D3D12 only and explicitly disables upstream examples, unit tests, shaders, profiling, compressed storage, PIX, SER, PIL, Vulkan and all download paths. Make any remaining upstream fetch a configure-time failure.
4. Build offline on Windows x64 with the recorded MSVC, Windows SDK and GPU driver. Validate that the public `art::rhi` headers remain free of QHWI includes/types and that `art_rhi` itself has no QHWI link edge.
5. Run the required capability matrix above. Capture adapter logs, device name/vendor/device ID, driver version, OS build, QHWI commit, compiler, SDK/tool versions and all pass/fail/skip outcomes.
6. Publish QHWI-002 evidence. Permanently adopt QHWI only if every required check passes and its redistributed source/license obligations are satisfied. Otherwise mark the gate failed, do not ship the adapter, and supersede ADR-004 with a replacement-backend decision.

## Assessment result

QHWI-001 is **done**: its authoritative source, provisional revision/license, supported-toolchain matrix, build-policy conflict, required/optional capability plan and adoption criteria are recorded. QHWI-002 is ready but remains an implementation/adoption gate, not an approved dependency. M2 remains in progress.

## Sources

The assessment is based on Qualcomm's upstream [README](https://github.com/qualcomm/qhwi/blob/main/README.md), [root CMake configuration](https://github.com/qualcomm/qhwi/blob/main/CMakeLists.txt), [library CMake configuration](https://github.com/qualcomm/qhwi/blob/main/qhwi_lib.cmake), and the public [repository](https://github.com/qualcomm/qhwi). Revision resolution used `git ls-remote` on 2026-10-15.
