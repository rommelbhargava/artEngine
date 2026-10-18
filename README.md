# artEngine

A modular real-time rendering engine built around reusable task descriptions, explicit resource ownership and capability-driven rendering features.

**Current state:** C++20/CMake foundations and a Windows QHWI/Slang viewer rendering textured glTF scenes with PBR direct lighting, HDR environment IBL, LTC rectangular area lights, cached cascaded sun shadows, a bounded 64-light clustered path, fly controls, Dear ImGui and Tracy. Lighting uses shared graph recording and budgeted, fence-retired cluster/constant buffers. Broader renderer/runtime work remains in [TASKS.md](TASKS.md).

**LIGHT-003 HDR IBL and LIGHT-004 cascaded sun shadows are implemented and validated.** See [environment lighting](docs/environment-ibl.md) and [cascade controls, measurements and limits](docs/cascaded-shadows.md). **LIGHT-005 LTC area lights are implemented;** see [controls, provenance and validation](docs/ltc-area-lights.md). The [active delivery order](TASKS.md) records the current queue.

## Start here

1. [Vision and MVP contract](docs/architecture/ARC-001-vision-and-mvp.md)
2. [Module boundaries](docs/architecture/ARC-002-module-boundaries.md)
3. [ARC-003 and eight ADRs](docs/architecture/ARC-003-decisions.md)
4. [Milestones and Jira-style backlog](TASKS.md)
5. [Dependency clarifications](docs/architecture/dependency-contract.md)

## MVP

Import a glTF scene, render physically based materials, create a configurable 5 × 5 material cube matrix through validated commands, and change supported rendering techniques without restarting. Include depth, opaque shading, directional/point/spot lights, basic shadows, ambient occlusion, tone mapping and presentation. Demonstrate AO Off → SSAO → GTAO behind a stable logical output.

Full animation, massive worlds, neural rendering, ray tracing, multi-queue optimization and a complete editor are later roadmap work, not initial MVP requirements.

## Repository map

| Directory | Role |
|---|---|
| libs/ | Independently reusable infrastructure |
| engine/ | Features and runtime composition |
| integrations/ | Replaceable external adapters |
| apps/ | Human and automated clients |
| [examples/](examples/README.md) | Executable architecture proofs, planned |
| [tests/](tests/README.md) | Unit, integration and architectural checks, planned |
| [docs/](docs/README.md) | Contracts and decision records |

- [core](libs/core/README.md)
- [diagnostics](libs/diagnostics/README.md)
- [task-core](libs/task-core/README.md)
- [task-executors](libs/task-executors/README.md)
- [asset-core](libs/asset-core/README.md)
- [scene-core](libs/scene-core/README.md)
- [rhi](libs/rhi/README.md)
- [gpu-memory](libs/gpu-memory/README.md)
- [render-graph](libs/render-graph/README.md)
- [engine-command](libs/engine-command/README.md)
- [renderer](engine/renderer/README.md)
- [animation](engine/animation/README.md)
- [world-streaming](engine/world-streaming/README.md)
- [neural-runtime](engine/neural-runtime/README.md)
- [engine-runtime](engine/engine-runtime/README.md)
- [qhwi-adapter](integrations/qhwi/README.md)
- [mcp-server](integrations/mcp-server/README.md)
- [asset-importers](integrations/asset-importers/README.md)
- [editor](apps/editor/README.md)
- [viewer](apps/viewer/README.md)
- [benchmark](apps/benchmark/README.md)
- [cli](apps/cli/README.md)

## Permanent architecture rules

- task-core describes generic work and does not create threads or know graphics exists.
- Lower modules never depend on higher modules; runtime composes infrastructure.
- QHWI remains private to its adapter and provisional until its validation gate passes.
- Assets and authoritative scene state remain separate from GPU resources and render-scene caches.
- Render-graph compiles declared resource accesses; features consume logical outputs.
- Editor, CLI and MCP share engine commands. Networking threads enqueue work at safe points.
- Neural runtime remains independent of graphics; optional interop is a separate target.
- Every object has one owner; asynchronous work extends required lifetimes explicitly.

## Development sequence

ARC-004, CORE-001 and CORE-002 are implemented. DEP-001 dependency policy is implemented. TEST-001 integrates pinned Catch2 and named tests. TEST-002 enforces module boundaries and independent reuse. M0 is complete. TG-001 implements generic graph validation and immutable ordered snapshots. TG-002 adds sequential lifecycle execution, failure propagation and reverse cleanup. TG-003 adds bounded parallel execution and cooperative cancellation. TG-004 adds correlated tracing and repeatable CPU benchmarks. M1 is complete. RHI-001 supplies the initial backend-neutral device/resource/command contract and validators. QHWI-001 records Qualcomm's provisional source assessment. QHWI-002 vendors the pinned offline wrapper and packages, and the viewer now imports and presents indexed glTF geometry through QHWI. ASSET-001 supplies a headless CPU registry; IMPORT-001 adds an opt-in cgltf-backed glTF importer with pinned offline provenance and headless fixture coverage; SCENE-001 supplies authoritative headless entities, hierarchy, propagated transforms and incremental changes; CMD-001 supplies shared validated commands with transactions, undo and replay. CMake 3.24+ and C++20 are required; test dependencies are pinned in dependencies/manifest.json. core, diagnostics, task-core, task-executors, rhi, asset-core, scene-core, engine-command and the opt-in importer are compiled libraries; the remaining module targets are INTERFACE scaffolds awaiting implementation.

See dependencies/README.md and THIRD_PARTY_NOTICES.md for adoption, pinning and notice policy. A project license has not been selected.

## Provenance

[Rendering Engine Plan](https://chatgpt.com/c/6acf046c-4060-83e8-95ff-3ba8f70ce1c4) supplied ARC-001, ARC-002 and ADR defaults. ARC-003, detailed module guides and M0–M8 scheduling are editorial elaborations of that contract, not completed implementation.

## Build the scaffold

With Visual Studio 2022 C++ tools installed, run from the repository root:

```powershell
cmake -DART_DEPENDENCY_NAME=catch2 -DART_DEPENDENCY_SCOPE=tests -DART_ALLOW_DEPENDENCY_DOWNLOADS=ON -P cmake/PrimeDependencies.cmake
cmake --preset windows-task-only
cmake --build --preset windows-task-only
ctest --preset windows-task-only
```

Use windows-full to configure all planned library scaffolds. Ninja presets are also provided but have not been tested locally. Testing-enabled builds require the prepared Catch2 cache; prime it once using the command below. Production builds can set BUILD_TESTING=OFF. See [ARC-004](docs/architecture/ARC-004-repository-scaffolding.md) and [build validation](docs/build-validation.md).

## Dependency policy

[Manifest and offline-cache instructions](dependencies/README.md) · [Third-party notices](THIRD_PARTY_NOTICES.md). Configure validates pinned dependency metadata. Source downloads default OFF; Catch2 3.16.0 is adopted for tests only; runtime libraries do not link it.

## Architecture checks

Configure validates actual target links and first-party includes against the [module contract](docs/architecture/modules.json). CI tests forbidden changes and a standalone four-module consumer before fetching Catch2. See [enforcement rules](docs/architecture/enforcement.md).
