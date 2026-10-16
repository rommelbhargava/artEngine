# RHI-001 — backend-neutral contract validation

Verified 2026-10-15 on Windows x64, MSVC 19.37.32824 and CMake 3.31.2.

- Full-module Debug configure/build passed, including independent compilation of Types.hpp, Device.hpp and Validation.hpp.
- Full headless suite: 47/47 passed. Four new RHI cases cover malformed versus unsupported buffer descriptions, texture formats/mips/usages, overflow-safe copy ranges and overlap, and Unsupported/DeviceLost transport through an adapter interface.
- The adapter used by tests is deliberately unavailable: it demonstrates implementability and error transport only. It does not emulate native GPU operations or prove device-loss recovery.
- A source-subset consumer using only core and rhi built and ran in Debug and Release without QHWI, engine sources, Catch2 or graphics SDK headers.
- Existing core/task/diagnostics tests, module boundaries and task independence checks passed in the same full suite. The optional benchmark remains covered by the separate 42-test task-only run from TG-004.
- `git diff --check` passed.

The [RHI contract](../libs/rhi/README.md) defines external synchronization, command states, resource retention, queue timeline fences, timeout semantics, capability rejection and terminal DeviceLost behavior. Native submission, rendering, GPU lifetime conformance, barriers and presentation are not implemented or hardware-tested here. Shader/pipeline/draw and swapchain APIs require subsequent contract extensions before the QHWI-002 triangle/adoption gate can pass.

RHI-001's initial device/resource/command/fence/capability acceptance criteria are complete. QHWI-001 is ready to identify and assess the authoritative backend source. M2 remains in progress.
