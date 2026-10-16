# QHWI-002 — D3D12 adoption gate result

Gate run 2026-10-15 on Windows x64.

| Item | Observed value |
|---|---|
| QHWI revision | `12b5d8d46b1e126439f4baa6588a8ff7fc1c4aba` |
| QHWI submodule revisions | QRE `a02bd270747bcef41ba1da1980a0f76034fee945`; D3D12MemoryAllocator `1d86c1130f61453634b1df85782e1fecfd59a525` |
| Compiler / build system | MSVC 19.37.32824, Visual Studio 2022 x64, CMake 3.31.2 |
| Windows SDK | 10.0.22621.0 targeting Windows 10.0.26200 |
| Local DXC | Vulkan SDK 1.3.296.0 `dxc.exe` |
| Enumerated adapters | AMD Radeon PRO W6800 and Radeon PRO W7800, driver 32.0.21030.2001 |
| Candidate backend | D3D12 only; Vulkan, profiling, PIX, SER, PIL, compressed storage, examples and QHWI unit tests disabled |

## Result: failed before adapter integration

QHWI itself compiled into `qhwi.lib` with its D3D12 path after shader generation was enabled and the locally installed DXC was supplied using a forward-slash path. This is only a library-build observation. No artEngine adapter, device creation, resource round trip, submission/fence, shader pipeline, triangle, resize, teardown or GPU correctness test passed; none may be inferred from the static-library artifact.

The adoption gate fails the current artEngine dependency contract because QHWI's D3D12 CMake path unconditionally uses FetchContent to acquire these packages:

| Acquired by QHWI during evaluation | Upstream mechanism | Why it fails artEngine policy |
|---|---|---|
| Microsoft.Direct3D.D3D12 / Agility SDK | `DownloadExtractFile(d3d12 ...)` | Unpinned download inside upstream configure; not an artEngine manifest/cache entry |
| WinPixEventRuntime | `DownloadExtractFile(pix ...)` | Unpinned download inside upstream configure; not an artEngine manifest/cache entry |

QHWI also requires generated `qhwi_shaders.h` for the normal library even with the upstream shader option off. Enabling shader generation while `QHWI_DOWNLOAD_DXC=OFF` initially failed because no compiler path was supplied. It succeeded only after providing the locally installed DXC path. That local SDK compiler has no artEngine manifest identity, redistribution decision or reproducible acquisition path.

These facts violate DEP-001: downloads must be explicit, archive-hash verified, retained with notices, and disabled by default. The local build therefore did **not** use an acceptable production integration path. No QHWI code, archive, generated shader, package or license has been added to the repository or dependency cache.

## Attempt log

1. Configured D3D12-only QHWI with `QHWI_DOWNLOAD_DXC=OFF`, no Vulkan/examples/tests/profiling/PIX/SER/PIL/compressed storage. The main library failed because `qhwi_shaders.h` was absent.
2. Enabled upstream shader generation with downloads still off. It failed because QHWI passed empty DXC paths to its shader script.
3. Supplied the local Vulkan SDK DXC using Windows backslashes. QHWI's Python shader invocation failed to launch it.
4. Supplied the same compiler using forward slashes. Shader generation and `qhwi.lib` succeeded. The CMake build directory nevertheless contained FetchContent-populated `d3d12` and `pix` trees, proving the configuration was not offline-policy compliant.

The generated-shader path also emitted D3D12 compilation warnings that Vulkan-specific `push_constant` attributes were ignored. They did not fail the build, but must be reviewed if a future wrapper pins this compiler/toolchain.

## Required decision before work can resume

QHWI-002 has not met its acceptance criteria. A replacement ADR is required before a production adapter is implemented. It must choose one of these paths:

1. **Offline QHWI wrapper:** approve a maintained integration patch that removes upstream FetchContent, takes D3D12/PIX/DXC only from artEngine's explicitly pinned archives or approved SDK contract, reconstructs QHWI's required source layout, and then runs the complete hardware matrix.
2. **Replacement backend:** supersede ADR-004 with a selected direct D3D12 or alternate RHI backend and revise QHWI-dependent backlog links.

Either decision must define redistributed third-party material, version/hash ownership, toolchain requirements and a real GPU acceptance matrix. Until then, `art_rhi` remains backend-neutral and the repository stays free of QHWI dependencies.

## Evidence boundaries

The assessment source is outside the repository in a temporary workspace. Its only persistent evidence is this report and the recorded upstream revision. The temporary workspace may be discarded without affecting artEngine. The [QHWI-001 assessment](qhwi-assessment.md) remains the source and capability review; this document records the attempted adoption gate.
