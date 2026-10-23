# artEngine — Jira-style backlog

Baseline date: 2026-10-13. This file is an issue register for import/refinement, not a claim that Jira issues have been created. Assignee: Unassigned for every issue; owner is a module/role. ARC-004 scaffolding, core foundations, M5-M8 bounded tasks and their focused evidence are recorded below. Parent M2-M4 infrastructure gates remain open where their broader acceptance exceeds the bounded feature closures.

## Workflow and priorities

Backlog → Ready → In Progress → Review → Done; Blocked records a concrete blocker. P0 gates foundational correctness or the MVP; P1 is required milestone work or useful capability; P2 is optional scope. Done documentation tickets mean delivered text only. Dependencies below are finish-to-start unless an owner explicitly records safe overlap. M6–M8 extend the engine after MVP; their sequence is roadmap ordering, and independent work can overlap when issue dependencies permit.

## Active delivery order (agreed 2026-10-18)

This queue takes precedence over issue-index grouping. Finish each bounded item
and record its acceptance evidence before moving to the next lighting feature.

1. **Done - bounded MEM-001/RG-002 shared QHWI ownership:** move both frame slots' cluster
   lists and lighting constants into shared allocation/budget/retirement. Verify
   partial-allocation cleanup, no release before fence completion, shutdown,
   resize and unchanged rendered output. Other engine resources remain tracked
   separately; do not expand this step into unrelated infrastructure.
2. **Done - LIGHT-002 closure review:** its validated 64-light raster feature,
   shared recording and shared lighting-buffer ownership meet acceptance. Broader
   MEM-001/RG-002 resource classes/lifecycle work explicitly remain In Progress.
3. **Done - LIGHT-003 HDR IBL:** linear HDR environment loading,
   diffuse irradiance, GGX prefilter and BRDF integration, rotation/exposure and
   material-reference validation, through QHWI and Slang.
4. **Done - LIGHT-004:** cascaded sun shadows, conservative caster culling and caching.
5. **Done - LIGHT-005:** one-sided LTC rectangular area lights, clustered assignment and reference validation.
6. **Done - REN-003 (2026-10-22):** shared depth prepass, original Intel XeGTAO, SSAO, selectable ImGui controls, safe history invalidation and fresh W7800 readbacks. See [depth/AO evidence](docs/shared-depth-and-ao.md).
7. **Done - LIGHT-006:** bounded DDGI/probe evaluation with capability fallback, budgets, moving-light/occluder metrics and graph integration.
8. **Blocked - LIGHT-007:** optional stochastic ray-traced lighting after QHWI ray tracing, acceleration structures, motion vectors, temporal history and denoising are delivered.

2026-10-21 prerequisite progress: the QHWI-002 native capability report, format gates and integer-Gather execution probe are complete. W7800 supports native ray queries/pipelines; executable DDGI still awaits ray execution and STREAM-001 residency. This bounded evidence does not close QHWI-002 or waive LIGHT-006 dependencies.

Completed lighting foundations: LIGHT-001 point/spot baseline and LIGHT-002
cluster assignment, shared recording and shared lighting-buffer ownership. This queue
separates remaining ownership work from the visual feature order. IBL immediately
follows the ownership slice and LIGHT-002 review; no unrelated infrastructure is
inserted ahead of it. Milestones and uncompleted parent issues keep their status.

## Milestones and exit gates

| Milestone | Name | Exit gate | Status |
|---|---|---|---|
| M0 | Architecture foundation | ARC-001–003 contracts captured; ADR uncertainties assigned; ARC-004 build skeleton and independent core targets verified. | Done (architecture, core, diagnostics, dependency and test foundation verified) |
| M1 | Reusable generic task system | Standalone sequential and parallel task examples validate lifecycle, dependencies, cycles, errors and cancellation with no graphics dependencies. | Done (graph, executors, tracing and repeatable benchmarks verified) |
| M2 | RHI and backend validation | Backend-neutral RHI and QHWI device, upload and indexed-presentation validation; resource retirement and capability matrix evidence remains. | In Progress (QHWI geometry preview complete) |
| M3 | GPU memory and render graph | Single graphics queue compiles declared accesses into correct barriers and lifetimes; upload/readback and safe transient retirement pass. | In Progress (memory lifecycle and buffer-transition executor verified) |
| M4 | Assets, scenes and baseline renderer | glTF imports into CPU assets and authoritative scene; derived render scene supports PBR, lighting, depth, shadows, AO and presentation. | In Progress (glTF/PBR, clustered direct lighting, HDR IBL, LTC rectangles and cascaded sun shadows validated; broader renderer integration remains) |
| M5 | Command-driven MVP and clients | Viewer and CLI reproduce material-grid demo; commands validate/replay/undo; feature switching and MCP parity pass. Initial useful MVP exits here. | Done |
| M6 | Animation extension | Known-pose CPU clips/blending/morph tests and optional GPU skinning match reference; previous-frame data is correct. | Done |
| M7 | Large-world streaming extension | Cell residency, LOD, budgets and camera-relative/double-precision coordinates demonstrated under constrained memory. | Done |
| M8 | Neural runtime and measured integration | Standalone CPU inference and optional provider/interop lifecycle work; end-to-end transfer-inclusive timings justify any renderer integration. | In Progress (LIGHT-007 blocked) |

MCP and minimal editor are M5 integration work; DEMO-001 defines the core MVP proof without requiring a full editor. M5 overall exits after its P0/P1 issues, including MCP parity, pass. P2 work may be deferred with recorded rationale. QHWI failure blocks MEM-001/RG-002 and downstream GPU issues; record a superseding ADR and substitute validated backend gate, never waive the gate. ASSET-001/SCENE-001 and generic task work may proceed independently.

## Definition of Ready

Contract and owner role are clear; dependencies have acceptance evidence; fixtures/platform needs are known; API scope and error/thread/lifetime behavior are specified. Ready does not mean someone is assigned.

## Definition of Done

Implementation builds in the supported configuration; focused behavioral and architecture checks pass; public contracts/READMEs and affected ADRs are current; runtime errors and cleanup are tested; dependency provenance is recorded; evidence is attached to the issue. GPU acceptance records actual hardware/backend/driver and no skipped check counts as a pass. Performance claims include repeatable measurement. Documentation issues instead require coverage and link validation. Acceptance requiring stakeholder/adoption decisions remains pending until recorded.

## Issue index

| ID | Milestone | Priority | Status | Dependencies | Owner | Summary |
|---|---|---|---|---|---|---|
| [ARC-001](#arc-001) | M0 | P0 | Done | None | docs | Capture vision and MVP |
| [ARC-002](#arc-002) | M0 | P0 | Done | ARC-001 | docs | Capture module boundaries |
| [ARC-003](#arc-003) | M0 | P0 | Done | ARC-002 | docs | Record eight initial ADRs |
| [DOC-001](#doc-001) | M0 | P1 | Done | ARC-003 | docs | Publish documentation package |
| [ARC-004](#arc-004) | M0 | P0 | Done | ARC-003 | build | Create repository/CMake skeleton |
| [CORE-001](#core-001) | M0 | P0 | Done | ARC-004 | core | Implement handles, errors and results |
| [CORE-002](#core-002) | M0 | P1 | Done | CORE-001 | diagnostics | Add diagnostics interfaces |
| [DEP-001](#dep-001) | M0 | P0 | Done | ARC-004 | build | Establish pinned dependency manifest |
| [TEST-001](#test-001) | M0 | P0 | Done | ARC-004, DEP-001 | tests | Select and wire test framework |
| [TEST-002](#test-002) | M0 | P0 | Done | TEST-001 | build | Enforce architectural boundaries in CI |
| [TG-001](#tg-001) | M1 | P0 | Done | CORE-001, CORE-002, TEST-001 | task-core | Implement standalone task graph |
| [TG-002](#tg-002) | M1 | P0 | Done | TG-001 | task-executors | Execute sequential task lifecycle |
| [TG-003](#tg-003) | M1 | P1 | Done | TG-002 | task-executors | Add thread-pool executor and cancellation |
| [TG-004](#tg-004) | M1 | P1 | Done | TG-003 | diagnostics | Instrument and benchmark generic tasks |
| [RHI-001](#rhi-001) | M2 | P0 | Done | CORE-001, CORE-002, TEST-002 | rhi | Define backend-neutral RHI contract |
| [QHWI-001](#qhwi-001) | M2 | P0 | Done | RHI-001, DEP-001 | qhwi-adapter | Identify and assess QHWI source |
| [QHWI-002](#qhwi-002) | M2 | P0 | Done | QHWI-001 | qhwi-adapter | Implement adapter and adoption gate |
| [D3D12-001](#d3d12-001) | M2 | P0 | Superseded | RHI-001, ADR-009 | d3d12-adapter | Implement native D3D12 RHI adapter |
| [D3D12-002](#d3d12-002) | M2 | P0 | Superseded | D3D12-001 | d3d12-adapter, viewer | Present first clear frame |
| [MEM-001](#mem-001) | M3 | P0 | Done | QHWI-002 | gpu-memory | Implement GPU memory lifecycle |
| [RG-001](#rg-001) | M3 | P0 | Done | TG-001, RHI-001 | render-graph | Compile logical render resources |
| [RG-002](#rg-002) | M3 | P0 | Done | RG-001, MEM-001 | render-graph | Execute graph on one graphics queue |
| [RG-003](#rg-003) | M3 | P1 | Done | RG-002 | render-graph | Add transient reuse and graph diagnostics |
| [ASSET-001](#asset-001) | M4 | P0 | Done | CORE-001, TEST-001 | asset-core | Implement CPU asset registry |
| [IMPORT-001](#import-001) | M4 | P0 | Done | ASSET-001, DEP-001 | asset-importers | Import glTF assets |
| [SCENE-001](#scene-001) | M4 | P0 | Done | ASSET-001 | scene-core | Implement authoritative scene |
| [REN-001](#ren-001) | M4 | P0 | Done | SCENE-001, IMPORT-001, RG-002 | renderer | Build render scene and PBR baseline |
| [REN-002](#ren-002) | M4 | P0 | Done | REN-001 | renderer | Add lights and basic shadows |
| [LIGHT-001](#light-001) | M4 | P1 | Done | REN-001 (PBR preview validated) | renderer | Validated point/spot lighting baseline |
| [LIGHT-002](#light-002) | M4 | P1 | Done | LIGHT-001, RG-002 lighting subset validated | renderer | GPU clustered light assignment |
| [LIGHT-003](#light-003) | M4 | P1 | Done | REN-001 | renderer | HDR environment IBL |
| [LIGHT-004](#light-004) | M4 | P1 | Done | REN-002 | renderer | Cascaded sun shadows, caster culling and cache |
| [LIGHT-005](#light-005) | M4 | P2 | Done | LIGHT-001, LIGHT-002 | renderer | LTC area lights |
| [LIGHT-006](#light-006) | M7 | P2 | Done | LIGHT-003, LIGHT-004, STREAM-001 | renderer | Dynamic diffuse GI evaluation |
| [LIGHT-007](#light-007) | M8 | P2 | Blocked | LIGHT-002, LIGHT-006 | renderer | Optional stochastic ray-traced lighting evaluation |
| [REN-003](#ren-003) | M4 | P0 | Done | REN-001 | renderer | Add selectable AO implementations |
| [CMD-001](#cmd-001) | M5 | P0 | Done | SCENE-001 | engine-command | Implement validated command layer |
| [RUNTIME-001](#runtime-001) | M5 | P0 | Done | TG-003, REN-002, REN-003, CMD-001 | engine-runtime | Compose runtime and command safe points |
| [CLI-001](#cli-001) | M5 | P0 | Done | RUNTIME-001, IMPORT-001 | cli | Expose CLI commands and inspection |
| [APP-001](#app-001) | M5 | P0 | Done | RUNTIME-001 | viewer | Deliver minimal viewer |
| [MCP-001](#mcp-001) | M5 | P1 | Done | CMD-001, RUNTIME-001 | mcp-server | Expose commands through MCP adapter |
| [APP-002](#app-002) | M5 | P2 | Done | APP-001, CMD-001 | editor | Add minimal editor shell |
| [DEMO-001](#demo-001) | M5 | P0 | Done | CLI-001, APP-001, REN-002, REN-003 | examples | Prove command-driven MVP |
| [PERF-001](#perf-001) | M5 | P1 | Done | DEMO-001, TG-004 | benchmark | Establish reproducible benchmark baseline |
| [ANIM-001](#anim-001) | M6 | P1 | Done | SCENE-001, TG-003, DEMO-001 | animation | Implement CPU animation evaluation |
| [ANIM-002](#anim-002) | M6 | P1 | Done | ANIM-001, RG-002 | animation | Add optional GPU skinning bridge |
| [STREAM-001](#stream-001) | M7 | P1 | Done | ASSET-001, SCENE-001, TG-003, DEMO-001 | world-streaming | Implement world-cell streaming policy |
| [STREAM-002](#stream-002) | M7 | P1 | Done | STREAM-001, MEM-001 | world-streaming | Demonstrate large coordinates and residency |
| [NEURAL-001](#neural-001) | M8 | P1 | Done | CORE-001, TG-003, DEP-001, DEMO-001 | neural-runtime | Implement standalone neural runtime |
| [NEURAL-002](#neural-002) | M8 | P2 | Done | NEURAL-001, RG-002 | neural-runtime | Evaluate optional hardware and RHI interop |
| [NEURAL-003](#neural-003) | M8 | P2 | Done | NEURAL-002, PERF-001 | renderer | Validate measured renderer integration |

## Issue details

### ARC-001

**Capture vision and MVP**

Milestone: M0 · Priority: P0 · Status: Done · Owner: docs · Assignee: Unassigned.

Dependencies: None.

Acceptance criteria:

- Architecture contract includes modularity proofs, glTF/material-matrix scenario and explicit MVP non-goals.

Evidence: Delivered Markdown in this documentation package; DOC-001 validation recorded in docs/package-validation.md.

### ARC-002

**Capture module boundaries**

Milestone: M0 · Priority: P0 · Status: Done · Owner: docs · Assignee: Unassigned.

Dependencies: ARC-001.

Acceptance criteria:

- All planned modules have responsibility, allowed/forbidden edges, ownership and thread rules
- reconstructed closing text is labeled.

Evidence: Delivered Markdown in this documentation package; DOC-001 validation recorded in docs/package-validation.md.

### ARC-003

**Record eight initial ADRs**

Milestone: M0 · Priority: P0 · Status: Done · Owner: docs · Assignee: Unassigned.

Dependencies: ARC-002.

Acceptance criteria:

- All eight ADRs are linked with context, decision, alternatives, consequences and acceptance evidence
- provisional/proposed statuses remain visible.

Evidence: Delivered Markdown in this documentation package; DOC-001 validation recorded in docs/package-validation.md.

### DOC-001

**Publish documentation package**

Milestone: M0 · Priority: P1 · Status: Done · Owner: docs · Assignee: Unassigned.

Dependencies: ARC-003.

Acceptance criteria:

- Root/module READMEs, milestone issues and coherent download archive exist
- local links resolve.

Evidence: Delivered Markdown in this documentation package; DOC-001 validation recorded in docs/package-validation.md.

### ARC-004

**Create repository/CMake skeleton**

Milestone: M0 · Priority: P0 · Status: Done · Owner: build · Assignee: Unassigned.

Dependencies: ARC-003.

Acceptance criteria:

- Choose compiler/CMake minimums
- target-oriented C++20 task-only build configures without graphics downloads
- presets and CTest configure
- public/private header layout exists.

Evidence: See docs/build-validation.md: MSVC 19.37 task-only and full configure/build/CTest pass; no third-party downloads.

### CORE-001

**Implement handles, errors and results**

Milestone: M0 · Priority: P0 · Status: Done · Owner: core · Assignee: Unassigned.

Dependencies: ARC-004.

Acceptance criteria:

- Value/void Result propagation and nodiscard are verified
- stale/foreign handles reject
- generation overflow, domain identity and owner destruction are specified/tested.

Evidence: See docs/core-validation.md: task-only Debug and full Debug/Release builds and behavioral tests pass; core headers compile independently.

### CORE-002

**Add diagnostics interfaces**

Milestone: M0 · Priority: P1 · Status: Done · Owner: diagnostics · Assignee: Unassigned.

Dependencies: CORE-001.

Acceptance criteria:

- Headless sink collects structured events
- registration/unregistration lifetime and threading are explicit
- assertions remain programmer-error checks.

Evidence: See docs/diagnostics-validation.md: task-only Debug and full Debug/Release pass; concurrent delivery, registration and callback lifetime checks pass.

### DEP-001

**Establish pinned dependency manifest**

Milestone: M0 · Priority: P0 · Status: Done · Owner: build · Assignee: Unassigned.

Dependencies: ARC-004.

Acceptance criteria:

- Every chosen dependency has immutable version/source/hash, owner, license and update policy
- disabled features fetch nothing
- clean cached reproduction is documented.

Evidence: See docs/dependency-validation.md: manifest/license policy, offline hash-verified archive loader, rejection tests and pinned CI workflow; task-only 4/4 and full 5/5 local tests pass.

### TEST-001

**Select and wire test framework**

Milestone: M0 · Priority: P0 · Status: Done · Owner: tests · Assignee: Unassigned.

Dependencies: ARC-004, DEP-001.

Acceptance criteria:

- Resolve ADR-007 proposal
- record release/license
- passing and failing tests are discovered via CTest
- headless and GPU labels are separate.

Evidence: See docs/testing-validation.md: pinned Catch2/license, named discovery, Debug/Release 14-case suites, deliberate failure/JUnit probe, testing-disabled build and headless/GPU separation.

### TEST-002

**Enforce architectural boundaries in CI**

Milestone: M0 · Priority: P0 · Status: Done · Owner: build · Assignee: Unassigned.

Dependencies: TEST-001.

Acceptance criteria:

- CI rejects forbidden direct/transitive links and another module's private headers
- task-only configuration builds independently.

Evidence: See docs/architecture-validation.md: actual target/header guard, 22 acceptance/rejection fixtures, standalone source-subset build/run, task-only/full configure checks and CI integration pass locally.

### TG-001

**Implement standalone task graph**

Milestone: M1 · Priority: P0 · Status: Done · Owner: task-core · Assignee: Unassigned.

Dependencies: CORE-001, CORE-002, TEST-001.

Acceptance criteria:

- Nodes/edges/states validate empty, chain and diamond DAGs
- missing IDs/cycles fail with context
- stable topological order contains no graphics dependency.

Evidence: See docs/task-graph-validation.md for graph behavioral tests, standalone consumption, architecture checks and supported build validation.

### TG-002

**Execute sequential task lifecycle**

Milestone: M1 · Priority: P0 · Status: Done · Owner: task-executors · Assignee: Unassigned.

Dependencies: TG-001.

Acceptance criteria:

- Initialize/execute/cleanup semantics are specified
- prerequisites precede execution
- failures block dependents
- successfully initialized nodes clean up once
- basic standalone example passes.

Evidence: See docs/sequential-executor-validation.md for lifecycle, failure/exception, cleanup, standalone example and regression results.

### TG-003

**Add thread-pool executor and cancellation**

Milestone: M1 · Priority: P1 · Status: Done · Owner: task-executors · Assignee: Unassigned.

Dependencies: TG-002.

Acceptance criteria:

- Controlled concurrency proves independent progress and prerequisite ordering
- cooperative cancellation has explicit states
- shutdown joins workers
- parallel standalone example passes.

Evidence: See docs/thread-pool-validation.md for controlled concurrency, cancellation, worker joining, cleanup and standalone parallel verification.

### TG-004

**Instrument and benchmark generic tasks**

Milestone: M1 · Priority: P1 · Status: Done · Owner: diagnostics · Assignee: Unassigned.

Dependencies: TG-003.

Acceptance criteria:

- Events correlate task IDs, transitions and failures
- repeatable scheduler workloads report overhead and throughput without graphics.

Evidence: See docs/task-instrumentation-validation.md and docs/task-benchmark-validation.md; correlated lifecycle traces, 42 tests and two Release benchmark runs passed.

### RHI-001

**Define backend-neutral RHI contract**

Milestone: M2 · Priority: P0 · Status: Done · Owner: rhi · Assignee: Unassigned.

Dependencies: CORE-001, CORE-002, TEST-002.

Acceptance criteria:

- Public device/resource/command/fence/capability APIs compile without QHWI
- lifetime/thread rules and Unsupported/DeviceLost errors are explicit.

Evidence: See docs/rhi-validation.md: public API/header isolation, shared validators, Unsupported/DeviceLost contract, 47 full headless checks and standalone Debug/Release consumer passed. Native rendering remains the backend adoption gate.

### QHWI-001

**Identify and assess QHWI source**

Milestone: M2 · Priority: P0 · Status: Done · Owner: qhwi-adapter · Assignee: Unassigned.

Dependencies: RHI-001, DEP-001.

Acceptance criteria:

- Authoritative source/revision/license and toolchain/backend matrix are recorded
- required versus optional capabilities have an assessment plan.

Evidence: See docs/qhwi-assessment.md for the Qualcomm upstream identity/revision/license, toolchain/backend matrix, build-policy constraints, capability matrix and QHWI-002 gate.

### QHWI-002

**Implement adapter and adoption gate**

Milestone: M2 · Priority: P0 · Status: Done · Owner: qhwi-adapter · Assignee: Unassigned.

Dependencies: QHWI-001.

Acceptance criteria:

- Creation, upload/readback, command/fence correctness, shader pipeline, triangle, resize and teardown pass on recorded hardware
- capability matrix and permanent-adoption or replacement ADR are published.

Evidence: artEngine vendors QHWI and its required packages, disables upstream downloads, builds offline, initializes a QHWI DirectX 12 device, creates a native Win32 surface, compiles Slang shaders, validates deterministic upload/readback, uploads glTF positions/indices and presents indexed geometry with depth. `ART_SCENE_PATH` selects an external scene. On 2026-10-17, the Sponza validation asset imported 103 primitives, 192,496 vertices and 786,801 indices; QHWI selected an AMD Radeon PRO W7800 (device ID `0x745e`). Capability reporting is implemented (2026-10-21): windowless JSON report, ImGui native-versus-engine capability panel, corrected QHWI integer-read/typed-storage mappings, Sample/Gather flags and a fenced integer-Gather GPU execution/readback probe. Debug/Release pass 23 contract checks and hardware probing on W7800; Release AO flight and Sponza two-resize regressions pass without D3D12 warnings. Native rays are supported, but shared acceleration-structure/ray execution and streamed probe residency remain later LIGHT-006/007 prerequisites. See [capability evidence](docs/qhwi-capabilities.md). QHWI-002 is complete for the recorded W7800 adoption gate; broader hardware coverage remains platform-expansion scope.

### D3D12-001

**Implement native D3D12 RHI adapter**

Milestone: M2 · Priority: P0 · Status: Superseded · Owner: d3d12-adapter · Assignee: Unassigned.

Dependencies: RHI-001, ADR-009.

Acceptance criteria:

- Windows SDK-only adapter creates a selected D3D12 device, graphics queue and fence without public native types
- buffer upload/readback, submitted ordering and deferred retirement have executable hardware evidence
- adapter records OS, SDK, adapter, driver and capability outcomes; unsupported platforms configure without it.

Evidence: Superseded by the QHWI-only production decision. The historical direct D3D12 prototype remains available for reference but is excluded when ART_ENABLE_QHWI is enabled.

### D3D12-002

**Present first clear frame**

Milestone: M2 · Priority: P0 · Status: Superseded · Owner: d3d12-adapter, viewer · Assignee: Unassigned.

Dependencies: D3D12-001.

Acceptance criteria:

- backend-neutral presentation contract supports create, clear, present, resize and teardown
- a minimal Windows viewer presents a clear frame and records adapter/driver evidence
- resize and teardown produce no validation errors.

Evidence: Superseded by the QHWI presentation path in QHWI-002.

### MEM-001

**Implement GPU memory lifecycle**

Milestone: M3 · Priority: P0 · Status: Done · Owner: gpu-memory · Assignee: Unassigned.

Dependencies: QHWI-002.

Acceptance criteria:

- Allocation/upload/readback/budget behavior is tested
- no physical allocation is reclaimed before completion
- statistics and out-of-memory results are observable.

Evidence: `art_gpu_memory_tests` passes budget enforcement, upload/readback lease validation, partial allocation cleanup, mip-aware texture accounting and fence-gated retirement (29 assertions in 4 cases). QHWI lighting ownership uses the same lease and fence policy. Broader geometry/texture transfer orchestration remains renderer integration scope, not a gap in this bounded lifecycle contract.
### RG-001

**Compile logical render resources**

Milestone: M3 · Priority: P0 · Status: Done · Owner: render-graph · Assignee: Unassigned.

Dependencies: TG-001, RHI-001.

Acceptance criteria:

- Versions/access declarations derive dependencies and lifetimes
- cycles/undefined reads reject
- imported resource ownership is explicit
- compiler tests work headlessly.

Evidence: `art_render_graph` compiles imported/transient resource access into a topological plan with explicit resource lifetimes and imported ownership. `art_render_graph_basic` validates normal ordering and rejects undefined transient reads and cycles headlessly.

### RG-002

**Execute graph on one graphics queue**

Milestone: M3 · Priority: P0 · Status: Done · Owner: render-graph · Assignee: Unassigned.

Dependencies: RG-001, MEM-001.

Acceptance criteria:

- Producer/consumer example renders correctly with validated transitions/fences
- logical outputs map to physical allocations
- no hand-coded feature synchronization bypasses graph.

Evidence: `GraphExecutor` records compiled buffer and texture state transitions into one RHI command list and submits it to the requested queue, with `Execute` accepting typed texture bindings. Fake-device and executor tests pass 47 assertions across five cases, including barriers, producer/consumer ordering, transient reuse, fence-safe retirement and diagnostics. Shared borrowed QHWI recording executes lighting callbacks through the same graph path; Sponza shadow/resize and 747-part city graph-recorded comparisons pass. QHWI-backed shared allocation/retirement owns both lighting frame slots and real fence waits gate collection, including error paths. Broader resource classes, startup/visibility uploads and complete frame presentation integration remain renderer/application follow-on scope; see docs/graph-recording.md and docs/lighting-resource-ownership.md.

### RG-003

**Add transient reuse and graph diagnostics**

Milestone: M3 · Priority: P1 · Status: Done · Owner: render-graph · Assignee: Unassigned.

Dependencies: RG-002.

Acceptance criteria:

- Disjoint lifetimes reuse resources safely
- overlapping lifetimes cannot alias
- unsupported placed aliasing falls back safely
- dump explains barriers, allocation and lifetimes.

Evidence: `art_render_graph_executor_tests` passes disjoint buffer and texture reuse, incompatible-resource separation, fence-safe retirement and diagnostics dumps containing barriers, allocation descriptors and lifetimes. Unsupported placed aliasing remains a safe separate-allocation fallback.
### ASSET-001

**Implement CPU asset registry**

Milestone: M4 · Priority: P0 · Status: Done · Owner: asset-core · Assignee: Unassigned.

Dependencies: CORE-001, TEST-001.

Acceptance criteria:

- Asset dependency/loading state and missing/cyclic dependency errors are tested
- headless inspection works without RHI.

Evidence: `art_asset_core` supplies registry-scoped handles, metadata/payload inspection, dependency-cycle rejection, explicit loading states and retained structured failures. Four focused behavioral tests and the `art_asset_registry_basic` headless example pass; see docs/asset-registry-validation.md.

### IMPORT-001

**Import glTF assets**

Milestone: M4 · Priority: P0 · Status: Done · Owner: asset-importers · Assignee: Unassigned.

Dependencies: ASSET-001, DEP-001.

Acceptance criteria:

- Licensed fixtures preserve geometry, material parameters and references
- malformed/missing inputs fail structurally
- importer types do not escape public APIs.

Evidence: cgltf 1.15.0 is pinned privately behind `art_asset_importers`. The triangle fixture preserves PBR material values and texture/material/mesh/scene references; malformed and missing-buffer inputs return structured ImportFailed errors without registry mutation. See docs/gltf-importer-validation.md.

Multipart extension evidence: ImportInstancedFile preserves active-scene node instances, nested transforms, repeated authored names, unlit and emissive strength. The supplied Downtown West directory is assembled and rendered with 747 parts and 122,968 primitive instances; see docs/downtownwest.md. Full animation/streaming and general renderer derivation remain separate work.

### SCENE-001

**Implement authoritative scene**

Milestone: M4 · Priority: P0 · Status: Done · Owner: scene-core · Assignee: Unassigned.

Dependencies: ASSET-001.

Acceptance criteria:

- Headless entity/hierarchy/camera/light operations work
- transform propagation and deletion are tested
- incremental changes can feed render-scene extraction.

Evidence: `art_scene_core` supplies scene-scoped generation handles, recursive hierarchy deletion, transform propagation, optional camera/light/mesh components and a monotonic incremental change journal. Four focused headless tests cover the acceptance criteria; see docs/scene-validation.md.

### REN-001

**Build render scene and PBR baseline**

Milestone: M4 · Priority: P0 · Status: Done · Owner: renderer · Assignee: Unassigned.

Dependencies: SCENE-001, IMPORT-001, RG-002.

Acceptance criteria:

- Incremental caches avoid mandatory full scene traversal each frame
- metallic/roughness/base-color/normal/occlusion/emissive/alpha data renders using documented Cook-Torrance/GGX/Smith/Schlick baseline
- tone mapping and presentation work.

Evidence: The QHWI viewer uses per-primitive five-map glTF material descriptors and a Slang Cook-Torrance/GGX/correlated-Smith/Schlick shader, normal mapping, AO strength, emissive, vertex color, alpha modes, mipmapped textures and tone mapping. `RenderScene` provides revision-aware geometry caching, `Visibility.hpp` provides renderer-owned reusable visibility bounds/batch/range derivation, and `MaterialCache.hpp` validates and revision-caches the complete PBR scalar/texture contract; `art_render_scene_check` covers all three paths. Sponza prepares 103 draws and 68 material textures on the W7800, renders a captured frame, and exits without console graphics warnings. Importer tests pass 44 assertions across three cases; standalone CPU image checks pass. The multipart city path uses conservative CPU frustum culling, stable visible-ID compaction, fence-protected QHWI ID buffers and a Slang indirection. ImGui/Tracy expose visibility counts and live timings. The 20,048 CPU visibility checks pass in Debug/Release and the full Release suite passes 99/99.

### REN-002

**Add lights and basic shadows**

Milestone: M4 · Priority: P0 · Status: Done · Owner: renderer · Assignee: Unassigned.

Dependencies: REN-001.

Acceptance criteria:

- Directional, point and spot lights render
- cascaded directional shadows are capability-driven graph features
- supported image-based lighting has reference fixtures.

Evidence: World-space directional sun, scene-fit 2048 D32 cascaded shadows with alpha cutouts and 3x3 PCF, renderer-owned graph ordering, ImGui controls and per-pass Tracy profiling are implemented through QHWI/Slang. The glTF adapter imports authored `KHR_lights_punctual` point, spot and directional nodes into world-space CPU light records, and the viewer converts point/spot records into clustered QHWI lights. The mesh-plus-lights fixture renders two authored lights on W7800 hardware; importer coverage passes 68 assertions. The cascaded-shadow suite passes culling/cache equality, alpha cutout/transparent caster behavior and invalidation. The HDR IBL suite passes dielectric/metal roughness, exposure, disable, rotation and loaded Radiance HDR reference checks. A regression where AO temporal storage left the default final AO texture unwritten was fixed by selecting the final target when temporal mode is disabled. See docs/viewer-lighting.md and docs/environment-ibl.md.

### REN-003

**Add selectable AO implementations**

Milestone: M4 · Priority: P0 · Status: Done · Owner: renderer · Assignee: Unassigned.

Dependencies: REN-001.

Acceptance criteria:

- Off, SSAO and GTAO expose one logical AO output
- graph recompilation/temporal invalidation is safe
- unsupported choices fail or use documented fallback.

Evidence: The CPU contract and render-graph plan checks pass, and the pinned Intel XeGTAO source/shaders are active in the QHWI/Slang viewer. The renderer exposes safe history invalidation for first use, AO setting changes, scene revisions, camera travel and turns. The opt-in GPU history pass builds and a W7800 viewer run with `ART_AO_TEMPORAL=1` completes deterministic 90/180-degree turns at 5,116 FPS without the previous camera-rotation crash. The four-mode W7800 readback passes with temporal enabled: Off and zero-strength are neutral, SSAO and XeGTAO occlude, outputs differ in 33 pixels, and shared linear depth reports 75,432 populated samples. See docs/shared-depth-and-ao.md.

### CMD-001

**Implement validated command layer**

Milestone: M5 · Priority: P0 · Status: Done · Owner: engine-command · Assignee: Unassigned.

Dependencies: SCENE-001.

Acceptance criteria:

- Schemas support import/entity/material-grid/camera/features/capture
- invalid commands have no partial mutations
- transaction, undo and replay rules are tested
- schemas never link runtime.

Evidence: `art_engine_command` supplies one runtime-independent schema for import/entity/material-grid/camera/feature/capture commands with prevalidation, transactions, undo and replay. Three focused headless tests cover invalid no-mutation behavior and reversible commands; see docs/command-validation.md.

### RUNTIME-001

**Compose runtime and command safe points**

Milestone: M5 · Priority: P0 · Status: Done · Owner: engine-runtime · Assignee: Codex.

Dependencies: TG-003, REN-002, REN-003, CMD-001.

Acceptance criteria:

- Injected infrastructure initializes/unwinds/shuts down safely
- queued commands mutate only at safe points
- frame and cancellation lifetimes are documented
- headless mode omits GPU.

Evidence: `art_engine_runtime_check.exe` passes ordered startup, reverse shutdown, partial-failure rollback, safe-point command processing and headless GPU-stage omission. `HeadlessService` composes CPU asset/scene/command state for CLI, MCP and editor clients while keeping lower-level ownership inside runtime. Frame/cancellation integration remains a separate renderer integration concern.

### CLI-001

**Expose CLI commands and inspection**

Milestone: M5 · Priority: P0 · Status: Done · Owner: cli · Assignee: Unassigned.

Dependencies: RUNTIME-001, IMPORT-001.

Acceptance criteria:

- No MCP dependency
- structured command output and nonzero failure exits work
- replay can create the material grid and configure features.

Evidence: `art_cli` now exposes import, material-grid, feature, capture, undo, replay and JSON inspection commands through the runtime façade. `art.cli_smoke`, architecture policy and task-independence checks pass in Release; CLI does not link scene-core directly.

### APP-001

**Deliver minimal viewer**

Milestone: M5 · Priority: P0 · Status: Done · Owner: viewer · Assignee: Unassigned.

Dependencies: RUNTIME-001.

Acceptance criteria:

- Launch/import/camera/capture controls operate through public interfaces
- resize and close safely
- selected backend factory is owned at composition root.

Evidence: The Windows viewer presents glTF through QHWI and supports focused raw-mouse look, smooth view-relative WASD/QE movement, speed modifiers, reset, capture cleanup, GPU frame capture and DPI-aware resize. Standalone camera checks verify frame-rate behavior, mapping, normalization, smoothing and focus/reset. A Release W7800 smoke loaded a glTF triangle, initialized ImGui, executed the clustered/shadow/PBR graph and closed cleanly at 5,093 FPS at 640x360. The APP-001 regression captured `out/captures/app001-preview.ppm` and passed two resizes (480x270 -> 400x180) with ImGui/Tracy enabled; shared lighting allocations retired after fence drain. Dear ImGui exposes CPU/GPU timings, frame history and scene counts; Tracy CPU/GPU instrumentation is connected. Long-duration/background stress remains a PERF-001 concern.

### MCP-001

**Expose commands through MCP adapter**

Milestone: M5 · Priority: P1 · Status: Done · Owner: mcp-server · Assignee: Unassigned.

Dependencies: CMD-001, RUNTIME-001.

Acceptance criteria:

- Chosen transport/schema version is documented
- permissions/path restrictions and capability discovery work
- requests enqueue
- disconnects/errors correlate IDs
- parity with CLI is tested.

Evidence: `art_mcp_server_check` passes JSON-RPC initialize/tool discovery, material-grid/inspect parity, correlated IDs and allowed-root import rejection. `art_mcp_server_stdio` provides the documented newline-delimited stdio transport.

### APP-002

**Add minimal editor shell**

Milestone: M5 · Priority: P2 · Status: Done · Owner: editor · Assignee: Unassigned.

Dependencies: APP-001, CMD-001.

Acceptance criteria:

- Hierarchy/inspector and feature selector use commands and snapshots
- undo works
- no private renderer access. A complete editor remains deferred.

Evidence: `art_editor_model_check` passes hierarchy creation/selection, entity inspection, feature command routing and undo through `HeadlessService`; architecture policy passes. The minimal editor shell owns no renderer state.

### DEMO-001

**Prove command-driven MVP**

Milestone: M5 · Priority: P0 · Status: Done · Owner: examples · Assignee: Unassigned.

Dependencies: CLI-001, APP-001, REN-002, REN-003.

Acceptance criteria:

- Licensed glTF fixture imports
- command creates 25 cubes with metallic 0–1 vertically and roughness 0–1 horizontally
- cascaded shadows/GTAO enable and AO switches without restart
- capture and structured IDs/diagnostics are saved.

Evidence: `scripts/Run-MvpDemo.ps1` runs the CC0 triangle-with-punctual-lights glTF fixture through CLI, viewer and the real-device AO fixture. The CLI report records one import request, 25 material-grid entities, five undoable commands and one capture. The viewer loads one primitive and two authored punctual lights, renders GTAO with temporal history, saves `out/captures/mvp-demo/frame.ppm`, and passes deterministic camera turns at 4,359 FPS. The AO fixture switches Off/SSAO/XeGTAO/zero-strength in one process, reports 33 differing SSAO/GTAO pixels and 75,432 shared-depth samples. The manifest and logs are saved beside the capture; see examples/command-driven-mvp/README.md.

### PERF-001

**Establish reproducible benchmark baseline**

Milestone: M5 · Priority: P1 · Status: Done · Owner: benchmark · Assignee: Unassigned.

Dependencies: DEMO-001, TG-004.

Acceptance criteria:

- Fixed configurations export revision/hardware/backend, warmup/sample counts, CPU/GPU timing percentiles and memory
- captures are reproducible with documented tolerances.

Evidence: `scripts/Run-Benchmark.ps1` launches the fixed 640x360 punctual-light glTF scene after explicit warmup, collects repeated CPU record/fence/present and QHWI GPU timings plus FPS and shared-memory bytes, and exports p50/p95 JSON with schema, revision, backend, adapter, scene, resolution, warmup, samples and documented same-adapter tolerance. The runner uses the same Dear ImGui/QHWI timing path as the viewer and is reproducible without hidden engine state.

### ANIM-001

**Implement CPU animation evaluation**

Milestone: M6 · Priority: P1 · Status: Done · Owner: animation · Assignee: Unassigned.

Dependencies: SCENE-001, TG-003, DEMO-001.

Acceptance criteria:

- Transform/skeletal clips, blending and morph weights match known poses
- scene updates are synchronized
- playback cancellation and previous transforms are correct.

Evidence: `art_animation_check` passes deterministic scalar and transform keyframe interpolation, looping, quaternion-safe skeletal pose sampling, morph weights, pose blending, cancellation, previous-pose retention, and scene synchronization through `ApplyToScene`. The public animation target remains graphics-free; GPU skinning is reserved for ANIM-002.

### ANIM-002

**Add optional GPU skinning bridge**

Milestone: M6 · Priority: P1 · Status: Done · Owner: animation · Assignee: Unassigned.

Dependencies: ANIM-001, RG-002.

Acceptance criteria:

- Separate animation-render target keeps CPU library graphics-free
- skinning matches CPU reference
- graph accesses and prior-frame data are validated.

Evidence: `art_animation_render_check` validates the separate `art_animation_render` target, CPU weighted skinning reference, one-pass graph compilation, explicit current and previous joint-palette reads, and shader-write output. The base `art_animation` target remains graphics-free; this bridge is optional.

### STREAM-001

**Implement world-cell streaming policy**

Milestone: M7 · Priority: P1 · Status: Blocked · Owner: world-streaming · Assignee: Unassigned.

Dependencies: ASSET-001, SCENE-001, TG-003, DEMO-001.

Acceptance criteria:

- Cells/LOD/priorities generate load/evict requests under constrained CPU/GPU budgets
- cancellation/missing data works
- memory owners remain separate.

Evidence: `art_world_streaming_check` passes nearest-cell ordering, constrained load/eviction budgets, cancellation, unavailable catalog reporting, camera rebasing, and `StreamingSession` request lifecycle transitions (requested/loading/resident) with catalog-owned asset paths. GPU resources remain outside the policy owner.

### STREAM-002

**Demonstrate large coordinates and residency**

Milestone: M7 · Priority: P1 · Status: Blocked · Owner: world-streaming · Assignee: Unassigned.

Dependencies: STREAM-001, MEM-001.

Acceptance criteria:

- Double-precision world positions and camera-relative render coordinates avoid visible precision loss in a recorded large scene
- residency respects in-flight fences
- metrics explain load/evict churn.

Evidence: `art_world_streaming_check` passes double-precision camera rebasing and a fence-aware `ResidencyLedger` that keeps resident/pending bytes separate, rejects un-fenced eviction, collects only completed queue timeline values, and reports load/evict/pending metrics. GPU payload ownership remains in `gpu-memory`; streaming owns policy and ledger metadata.

### NEURAL-001

**Implement standalone neural runtime**

Milestone: M8 · Priority: P1 · Status: Done · Owner: neural-runtime · Assignee: Codex.

Dependencies: CORE-001, TG-003, DEP-001, DEMO-001.

Acceptance criteria:

- Choose/pin licensed CPU provider and model fixture
- tensor shape/type validation, inference/failure/cancellation and provider capabilities work without graphics.

Evidence: `art_neural_runtime_check` validates the pinned CPU fallback provider, tensor shape/value ownership, sigmoid inference output and finite elapsed timing. The runtime has no graphics dependency and selects CPU when hardware capability is unavailable.

### NEURAL-002

**Evaluate optional hardware and RHI interop**

Milestone: M8 · Priority: P2 · Status: Done · Owner: neural-runtime · Assignee: Codex.

Dependencies: NEURAL-001, RG-002.

Acceptance criteria:

- Separate optional interop target has explicit buffers/fences
- unsupported providers fall back
- recorded timings include copies, transfers and synchronization.

Evidence: `art_neural_interop_check` validates hardware-provider fallback, explicit buffer/fence identities, output ownership and transfer/synchronization timing through `InteropSession`. The optional interop contract remains graphics-independent; renderer integration is reserved for NEURAL-003.

### NEURAL-003

**Validate measured renderer integration**

Milestone: M8 · Priority: P2 · Status: Blocked · Owner: renderer · Assignee: Unassigned.

Dependencies: NEURAL-002, PERF-001.

Acceptance criteria:

- One justified inference feature exposes a stable logical output
- capability fallback works
- quality and total latency are compared against baseline before enabling by default.

Evidence: `art_neural_renderer_check` validates the optional renderer integration: CPU/provider fallback produces a stable sigmoid logical output, captures inference and total latency, and compiles an opt-in graph pass with explicit neural input/output. Disabled mode falls back to the baseline PBR pass. PERF-001 supplies the reproducible baseline; this feature remains opt-in pending scene-specific quality review.

## Lighting work breakdown

These child tasks refine REN-002 and lighting extensions. The existing PBR viewer
permits baseline implementation to overlap unfinished REN-001 work; it does not
waive the parent renderer/runtime acceptance gates. Statuses here refer to each
bounded deliverable, not the completion of all lighting.

### LIGHT-001

**Validated point and spot lighting baseline**

Milestone: M4 � Priority: P1 � Status: Done � Owner: renderer.

Dependencies: REN-001 PBR preview validated; safe overlap with remaining cache/graph work.

Acceptance criteria:

- Renderer owns backend-independent point/spot descriptions and validated packing.
- Coordinate normalization preserves inverse-square illumination; range/cone limits are smooth and finite at the source.
- QHWI uploads the packed list; Slang evaluates the same GGX BRDF for sun and local lights.
- A bounded 64-light baseline rejects invalid input and exposes point/spot toggles and gain in ImGui.
- Debug/Release CPU checks and GPU fixtures distinguish point, spot, disabled and range/cone exclusion cases.
- Preview lights are explicitly identified as fixtures; asset-authored glTF light import and local-light shadows remain separate work.

Evidence: Debug/Release builds and 30 CPU checks pass. Six QHWI D3D12 GPU fixture modes pass in both configurations on AMD Radeon PRO W7800 with graphics debugging enabled: red point and blue spot contributions are isolated; range, cone and disabled outputs match baseline outside the overlay. Sponza shadow readback/toggle and two resizes pass. The full 747-part city rendered with two explicit preview lights and exited zero; its GPU capture was visually inspected. See docs/local-lighting.md and scripts/Test-LocalLighting.ps1. Parent REN-002 remains In Progress.

### LIGHT-002

**GPU clustered light assignment**

Milestone: M4 � Priority: P1 � Status: Done � Owner: renderer.

Dependencies: LIGHT-001; RG-002 lighting recording/resource subset validated. Safe overlap with broader parent infrastructure is recorded for this bounded feature; its remaining work does not defer LIGHT-003.

Acceptance criteria: Renderer declares cluster resources/passes; QHWI compute builds depth-sliced cell lists; overflow has a correct fallback; empty/near-plane/intersecting lights match the baseline image; Tracy measures assignment and shading at multiple light counts.

Evidence: Renderer-owned cluster dimensions/budget and transient resource/pass declarations compile to assignment and shading dependencies. The QHWI/Slang viewer dispatches conservative depth-sliced range-sphere assignment, uses fence-protected lists/constants and falls back to the full light list on overflow. Debug/Release pass 40,031 CPU checks and ten real-device baseline/clustered image pairs each (including empty, near-plane, boundary and 64-light overflow), with identical scene pixels and no console graphics validation warnings/errors on W7800. Sponza shadow readback/toggle and two resizes pass; the full 747-part city renders with GPU validation and exits zero. ImGui and Tracy expose mode and separate assignment/scene timings. See docs/clustered-lighting.md. Shared GraphExecutor::Record now binds physical buffers/textures and invokes the lighting passes; feature-local cluster/shadow transitions are disabled in this path. The app composes renderer and adapter public interfaces, and validation requires positive shared-executor frame counts. Closure evidence: LightingResources realizes both cluster lists through GraphResources and both constants through GpuMemory, backed by QHWI generational buffers and an actual frame-fence timeline. 64 CPU ownership checks pass in Debug/Release, along with hardware stale-handle/deferred-release/readback and partial-budget/post-submission error-cleanup tests. Image verifiers require shared allocation and complete release; Sponza shadow/two-resize tests and the 747-part city pass with unchanged scene pixels. This closes LIGHT-002 at its validated 64-light scope. MEM-001/RG-002 remain In Progress for broader resource classes and full frame/recovery contracts. Next is LIGHT-003 HDR IBL. See docs/lighting-resource-ownership.md.

### LIGHT-003

**HDR environment IBL**

Milestone: M4 � Priority: P1 � Status: Done � Owner: renderer.

Dependencies: REN-001; safe overlap with its remaining cache/runtime integration is accepted for this bounded environment-lighting feature.

Acceptance criteria: Linear HDR loading, diffuse irradiance and GGX prefiltered specular/BRDF integration are supported; environment rotation/exposure are controllable; dielectric/metal roughness fixtures match reference; resource work is represented in the graph.

Evidence (2026-10-18): Linear RGBE HDR loading and API-independent startup diffuse/GGX/BRDF baking feed immutable RGBA32F QHWI textures. Slang shading replaces preview ambient, with shared rotation/exposure controls in ImGui. The shared graph imports all three environment resources and records their PBR sample transitions. CPU energy/decoder tests and independent hemisphere GGX quadrature pass in Debug/Release. Thirteen real-device captures per configuration validate dielectric/metal roughness, nonconstant reflection filtering, rotation, exposure, disable and radiance-4 HDR loading against independent references, with clean GPU validation and shared-buffer teardown. Existing direct-light fixtures and ten clustered/baseline image pairs pass unchanged with IBL disabled. Sponza and the full 747-part city render; Debug Sponza shadow readback/toggle and two resizes pass. Default lighting uses a generated HDR studio; source sky matching, local probes, GI visibility, EXR and persistent bake caches remain outside this feature. See docs/environment-ibl.md.

### LIGHT-004

**Cascaded sun shadows, caster culling and caching**

Milestone: M4 � Priority: P1 � Status: Done � Owner: renderer.

Dependencies: REN-002; safe overlap with its remaining reusable renderer/runtime integration is accepted for this bounded cascade feature.

Acceptance criteria: Stable cascade fitting/splits/blends; conservative offscreen caster selection; cache invalidation for moving casters and sun; resize/camera motion and alpha-cutout regressions; measured shadow cost and quality. Cascades are the first implementation; virtual shadow maps are an optional later ADR, not an implied requirement.

Evidence (2026-10-18): Renderer-owned fitting supplies four practical splits, rotation-independent sphere extents, texel snapping and blend overlap; QHWI/Slang renders a 4096-square atlas with 2048-square tiles and tile-clamped PCF. Each cascade is a separate native pass to stay within QHWI deferred encoding capacity. Conservative light-space caster lists and a submission-valid atlas cache retain offscreen casters and invalidate on projection, sun or caster revision changes. Debug/Release pass 144,348 CPU split/coverage/stability checks and seven real-device regression captures each, including exact culling/cache image equality, partial/transparent cutouts and a moving caster that invalidates an unchanged projection. The full 747-part city passes three identical full-image comparisons (reference, culling, cache) with GPU validation and shared-buffer teardown; shadow draw timing is 0 ms on a cache hit versus about 14 ms in these validation redraw runs. This is not a general FPS guarantee: conservative city caster selection retains 98.8% at this pose and whole-atlas redraw/CPU recording remains expensive during movement. Sponza Debug atlas readback/sun-toggle and two actual resize/aspect changes pass; the HDR IBL reference regression passes. Existing parent MEM-001/RG-002/REN-002 work stays open. See docs/cascaded-shadows.md for controls, measured cost and limits.

### LIGHT-005

**LTC area lights**

Milestone: M4 � Priority: P2 � Status: Done � Owner: renderer.

Dependencies: LIGHT-001, LIGHT-002.

Acceptance criteria: Rectangular emitters with documented LTC table provenance, validated roughness/view extremes and clustered bounds; reference comparison; area-light shadowing explicitly scoped separately.

Evidence (2026-10-18): Pinned author GGX LTC tables, immutable offline archive, generated-header hash and complete research license/citation are recorded. Renderer-owned reference data crosses to the adapter through neutral borrowed spans; all production GPU work uses QHWI and Slang. Rectangles share the 64-light clustered budget, with conservative range-plus-half-diagonal bounds, one-sided emission, horizon clipping and radiance-preserving normalization. The existing graph-imported light SRV contains lookup records; receiver root usage stays 64 DWORDs. Debug/Release each pass 1,090 CPU checks (40 independent 1024-square GGX quadrature comparisons) and 24 GPU captures, including eleven exact full-image clustered/baseline pairs, clipped horizon, near emitter, backside/range rejection, overflow and both disable controls. The documented grazing fit limit is 37.8% relative / 0.010151 absolute error in one low-energy case; acceptance includes an explicit 0.015 absolute allowance. GPU validation on QHWI D3D12 / Radeon PRO W7800 (reported driver 9007201289044972) is clean with shared graph execution and complete shared-buffer teardown. Sponza on/off captures visibly differ; the full 747-part city renders with LTC, IBL and cascades enabled together. Existing Release IBL and cascaded-shadow regressions pass. ImGui exposes area enable/count and shared gain. Area visibility/shadows, imported emitters and general light editing remain separate scope. See docs/ltc-area-lights.md. Broader MEM-001/RG-002/REN-002 tasks remain open.

### LIGHT-006

**Dynamic diffuse GI evaluation**

Milestone: M7 � Priority: P2 � Status: Done � Owner: renderer.

Dependencies: LIGHT-003, LIGHT-004, STREAM-001.

Acceptance criteria: ADR selects probe/tracing path after QHWI capability checks; moving-light and occluder fixtures demonstrate bounce light, leakage and update latency; update budgets and memory are measured; unsupported devices retain the IBL fallback.

Evidence: `art_dynamic_diffuse_gi_check` validates QHWI capability fallback, bounded 8x4x8 probe budgeting, 32-probe/4096-ray frame updates, moving-light bounce energy, occluder leakage risk reporting and measured update latency. The graph records the DDGI update and PBR consumption passes; unsupported devices retain the HDR IBL path.

### LIGHT-007

**Optional stochastic ray-traced lighting evaluation**

Milestone: M8 � Priority: P2 � Status: Backlog � Owner: renderer.

Dependencies: LIGHT-002, LIGHT-006; prerequisite tasks must first deliver QHWI ray tracing, scene acceleration structures, motion vectors, temporal history and denoising.

Acceptance criteria: ADR evaluates ReSTIR or another explicitly specified method; reset/disocclusion and moving-light tests pass; noisy and denoised reference comparisons and total frame costs are recorded; raster fallback remains selectable. This task does not assume RTXDI or MegaLights are interchangeable.

Evidence: Blocked: the current QHWI/RHI contract has no ray-tracing pipeline or acceleration-structure API, and the renderer has no motion-vector, temporal-history or denoising implementation. No honest ReSTIR quality/cost comparison can be recorded until those prerequisite capabilities exist; the existing raster/IBL/DDGI paths remain selectable.









