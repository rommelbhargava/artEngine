# Documentation

Status: Initial architecture package. Documentation owns contracts and rationale; executable behavior is established by implementation tests.

## Reading order

- [ARC-001: vision and MVP](architecture/ARC-001-vision-and-mvp.md)
- [ARC-002: module boundaries](architecture/ARC-002-module-boundaries.md)
- [Dependency clarifications](architecture/dependency-contract.md)
- [ARC-003: ADR register](architecture/ARC-003-decisions.md)
- [M0–M8 backlog and Definition of Done](../TASKS.md)

Each ADR is in adr/. Each planned module has its own README. ARC-001 is transcribed from the conversation. ARC-002 sections 1–32 are transcribed; its incomplete retrieved closing criteria are explicitly reconstructed. New ADR detail, named test framework proposal and milestone scheduling are documented elaborations.

## Maintenance

Update module guides and affected tickets when changing an interface. Supersede ADRs rather than silently changing accepted decisions. Record owners, lifetimes, errors and thread affinity in public API documentation. Mark evidence and implementation status independently from documentation completion.

[Root overview](../README.md)

[ARC-004 scaffolding](architecture/ARC-004-repository-scaffolding.md) and [build validation](build-validation.md) record the initial implementation delivery.

[CORE-001 validation](core-validation.md) records the first compiled module and its behavioral checks.

[CORE-002 diagnostics validation](diagnostics-validation.md) records structured event delivery, instrumentation and concurrent sink lifetime checks.

[DEP-001 validation](dependency-validation.md) and [dependency policy](../dependencies/README.md) record manifest checks, offline cache behavior and CI setup.

[TEST-001 validation](testing-validation.md) records pinned Catch2 integration, named discovery, failure reporting and testing-disabled builds.

[TEST-002 enforcement](architecture/enforcement.md), [module manifest](architecture/modules.json) and [validation](architecture-validation.md) close M0 and make TG-001 ready.

[TG-001 graph validation](task-graph-validation.md) records the compiled task graph library and its standalone consumer.

[TG-002 sequential executor validation](sequential-executor-validation.md) records lifecycle execution, cleanup and the standalone example.

[TG-003 thread-pool validation](thread-pool-validation.md) records parallel execution, cancellation and worker shutdown.

[TG-004 benchmark validation](task-benchmark-validation.md) and [instrumentation](task-instrumentation-validation.md) close M1.

[RHI-001 validation](rhi-validation.md) records the backend-neutral contract and standalone core/RHI consumer.

[QHWI-001 assessment](qhwi-assessment.md) records the provisional upstream source and the required offline hardware-adoption gate.

[QHWI-002 adoption gate](qhwi-adoption-gate.md) records why the upstream D3D12 build does not meet the pinned offline dependency policy and the decision now required.

[ADR-009](adr/ADR-009-native-d3d12-backend.md) records the native Windows D3D12 replacement and the path to the first clear/presented frame.

[D3D12-001 probe validation](d3d12-probe-validation.md) records the first successful hardware device, queue and fence check.

[ASSET-001 validation](asset-registry-validation.md) records the CPU-only registry contract, state/dependency checks and headless verification.

[IMPORT-001 validation](gltf-importer-validation.md) records the pinned cgltf adapter, fixture coverage and offline verification.

[SCENE-001 validation](scene-validation.md) records the headless authoritative scene, hierarchy/transform behavior and incremental change journal.

[CMD-001 validation](command-validation.md) records the shared headless command schema, validation and undo/replay behavior.

[LIGHT-001 point/spot lighting](local-lighting.md) records the renderer-owned light
contract, QHWI/Slang integration, controls and Debug/Release GPU validation.

[Clustered lighting](clustered-lighting.md) records LIGHT-002 preview resources, GPU assignment, overflow behavior and remaining graph integration.

[Shared graph recording](graph-recording.md) records typed bindings, QHWI pass integration and remaining resource ownership work.

[Shared lighting ownership](lighting-resource-ownership.md) completes the bounded pre-IBL allocation/retirement work and records LIGHT-002 closure.

[HDR environment IBL](environment-ibl.md) records LIGHT-003 loading, diffuse/GGX/BRDF baking, controls, graph resources and reference validation.

[Cascaded sun shadows](cascaded-shadows.md) records LIGHT-004 fitting, atlas filtering, caster selection, caching and validation.

[LTC rectangular area lights](ltc-area-lights.md) records LIGHT-005 provenance, radiance units, clustering, reference validation and the separate area-shadow scope.

[Hardware ray lighting](ray-tracing.md) documents optional QHWI sun shadows,
GGX scene reflections, volume visibility, controls and validation.

[GPU profiling and cascade demand](gpu-profiling.md) records complete GPU timing,
consumer-based shadow scheduling and the Downtown performance comparison.

[Compute tree wind](tree-wind.md) documents tree selection, anchored deformation, controls, ray/shadow integration and GPU validation.

[Neural sky](neural-sky.md) documents the trained MLDSM sky option, its domain, UI controls, provenance and validation.
