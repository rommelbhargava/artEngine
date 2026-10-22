# Tests

Status: TEST-001 implemented. Catch2 3.16.0 (BSL-1.0) is pinned by release commit and archive SHA256 in the [manifest](../dependencies/manifest.json). Its license is retained in [catch2.txt](../dependencies/licenses/catch2.txt). It links only to test executables; production targets remain independent.

## Setup and run

From the repository root, prime the exact archive once on a connected machine:

```powershell
cmake -DART_DEPENDENCY_NAME=catch2 -DART_DEPENDENCY_SCOPE=tests -DART_ALLOW_DEPENDENCY_DOWNLOADS=ON -P cmake/PrimeDependencies.cmake
cmake --preset windows-task-only
cmake --build --preset windows-task-only
ctest --preset windows-task-only
```

Subsequent configure/build/test runs use the verified cache with downloads OFF. CI explicitly primes the archive before running offline configurations. Copy the cache with the source/toolchain for an offline machine; see [dependency instructions](../dependencies/README.md). First-time Catch2 compilation may take several minutes.

CTest automatically discovers four core and seven diagnostics cases via catch_discover_tests. Smoke, dependency-policy and framework-report checks are also registered. List cases with ctest --preset windows-task-only -N. Select a test using -R; use --output-junit <path> for a CTest JUnit report. The test labels are headless plus core, diagnostics, build, dependencies or framework.

Catch2 fatal assertions protect unsafe follow-on accesses. Checks before releasing/joining an active test thread are nonfatal so cleanup still completes. Concurrency tests use latches rather than sleep-based guesses.

## Debug, Release and tests disabled

```powershell
cmake --build out/build/windows-task-only --config Release
ctest --test-dir out/build/windows-task-only -C Release -L headless --output-on-failure --no-tests=error
cmake -S . -B out/build/no-tests -G "Visual Studio 17 2022" -A x64 -DBUILD_TESTING=OFF -DART_ENABLE_ENGINE=ON
cmake --build out/build/no-tests --config Debug
```

BUILD_TESTING=OFF omits Catch2 lookup/extraction/targets and all test executables. It does not require an archive cache. Both public module header checks remain build-time checks in testing-enabled configurations.

## Failure reporting proof

art_framework_probe contains one hidden, intentionally failing Catch2 case. Its CTest wrapper selects it explicitly and requires the pinned version's assertion-failure exit code 42 plus a JUnit report containing the intentional failure. The wrapper passes only when reporting works; it does not turn arbitrary crashes into successes. The deliberate case is not discovered as an ordinary failing test.

## Headless and GPU separation

All current cases are headless. Default test presets and the windows-headless CI job select only that label. GPU cases must carry gpu and must not also carry headless. The separate windows-gpu test preset filters gpu and treats an empty selection as an error.

The gpu-opt-in CI job runs only when manually dispatched with run_gpu=true. It requires a separately provisioned self-hosted Windows x64 runner labelled artengine-gpu, with VS 2022, CMake and the eventual required device/driver. No such runner or GPU tests are provisioned by TEST-001; do not enable that job until genuine GPU cases/runner exist. An unavailable device or skipped test never counts as GPU milestone evidence.

## Test tiers

| Tier | Evidence |
|---|---|
| Unit/headless | Handles/results, diagnostics and later generic tasks/assets/scenes/commands |
| Architecture | Independent builds, forbidden dependency closures, public/private headers (TEST-002) |
| GPU integration | Resource transfers/fences/presentation/barriers on recorded hardware (future) |
| End-to-end | glTF/PBR/material-grid commands and client parity (future) |
| Performance | Repeatable workloads, environment/revision, warmup/samples and timing/memory (future) |

Fixtures retain source/license metadata. Tests consume public module interfaces; production libraries never link tests/frameworks. Image checks use documented tolerances rather than assuming bit-identical output.

[TEST-001 validation](../docs/testing-validation.md) · [Definition of Done/backlog](../TASKS.md) · [ADR-007](../docs/adr/ADR-007-testing-framework.md)

## Architecture enforcement

TEST-002 adds art.architecture_policy (22 acceptance/rejection fixture projects) and art.task_independence (a source-subset build/run without engine or Catch2). Both carry headless/architecture labels. Configure also checks the real target/header graph. See [rules](../docs/architecture/enforcement.md) and [validation](../docs/architecture-validation.md).

## Viewer visibility check

When QHWI is enabled, art_qhwi_frustum_check is an explicitly buildable standalone
CPU check (also registered with CTest when BUILD_TESTING is on). It has no graphics
device, window, or external test-framework requirement:

```powershell
cmake --build out/build/windows-gltf-qhwi --config Release --target art_qhwi_frustum_check
.\out\build\windows-gltf-qhwi\integrations\qhwi\Release\art_qhwi_frustum_check.exe
```

Its 20,048 checks cover clip planes, transformed AABBs, a direct clip-space oracle
and stable visible-ID compaction. Real-device culling/shadow/resize validation and
city capture comparison are documented in [Downtown West](../docs/downtownwest.md).

## Local lighting checks

`art_local_lighting_check` validates renderer light packing and attenuation without
creating a GPU device. The explicitly built `art_local_lighting_gpu_check` and
`scripts/Test-LocalLighting.ps1` exercise real QHWI readback and compare six modes.
The GPU fixture is excluded from headless runs. See
[local lighting validation](../docs/local-lighting.md#validation) for commands.

`art_clustered_lighting_check` validates renderer cluster geometry/graph contracts.
`scripts/Test-ClusteredLighting.ps1` compares ten real-device clustered/baseline
image pairs; see [cluster validation](../docs/clustered-lighting.md).

`art_graph_recording_check` exercises mixed resources, preflight rejection,
callback/backend failures and alias/write hazards without a GPU. The clustered
GPU verifier requires shared-executor frame evidence. See
[graph recording validation](../docs/graph-recording.md#validation).

`art_lighting_resources_check` covers shared lighting budgets and retirement.
`art_qhwi_frame_memory_check` and `scripts/Test-LightingMemory.ps1` explicitly test
real-device lifetime and error cleanup; see [ownership validation](../docs/lighting-resource-ownership.md).

`art_ambient_occlusion_gpu_check` explicitly verifies depth coverage and actual
AO texture readbacks while switching Off/SSAO/GTAO/zero strength in one process.
It stays outside headless CTest. `scripts/Test-AmbientOcclusion.ps1` builds it and
rejects graphics validation warnings; see [depth/AO validation](../docs/shared-depth-and-ao.md).
The verifier runs both an occluding corner and an isolated oblique plane, so an
implementation that indiscriminately darkens surfaces also fails.
