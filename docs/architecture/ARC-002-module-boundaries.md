# artEngine — Module Boundaries and Dependency Rules

## Status

**Issue:** ARC-002  
**Priority:** P0  
**Milestone:** M0 — Architecture Foundation  
**Status:** Ready for implementation

---

# 1. Objective

Define the initial module boundaries for artEngine so that major systems remain reusable, testable, and independently replaceable.

This document establishes:

- What each module owns
- What each module may depend on
- What each module must not depend on
- Which APIs cross module boundaries
- Where external dependencies belong
- How ownership flows through the engine

The primary rule is:

> Lower-level modules must not know about higher-level engine concepts.

---

# 2. Top-Level Module Layout

```text
artEngine/
│
├── libs/
│   ├── core/
│   ├── task-core/
│   ├── task-executors/
│   ├── asset-core/
│   ├── scene-core/
│   ├── rhi/
│   ├── gpu-memory/
│   ├── render-graph/
│   ├── engine-command/
│   └── diagnostics/
│
├── engine/
│   ├── renderer/
│   ├── animation/
│   ├── world-streaming/
│   ├── neural-runtime/
│   └── engine-runtime/
│
├── integrations/
│   ├── qhwi/
│   ├── mcp-server/
│   └── asset-importers/
│
├── apps/
│   ├── editor/
│   ├── viewer/
│   ├── benchmark/
│   └── cli/
│
├── examples/
│   ├── task-graph-basic/
│   ├── task-graph-parallel/
│   ├── rhi-triangle/
│   ├── render-graph-basic/
│   └── scene-material-grid/
│
├── tests/
│
└── docs/
```

The final directory naming may evolve, but the dependency structure should remain equivalent.

---

# 3. Dependency Layers

The engine will use strict dependency layers.

```text
Layer 0
core
diagnostics

Layer 1
task-core
asset-core

Layer 2
task-executors
scene-core
rhi

Layer 3
gpu-memory
engine-command

Layer 4
render-graph
animation
world-streaming
neural-runtime

Layer 5
renderer

Layer 6
engine-runtime

Layer 7
mcp-server
editor
viewer
benchmark
cli
```

A module may depend on modules in lower layers.

A lower layer must never depend on a higher layer.

---

# 4. core

## Responsibility

Provide minimal reusable engine-independent utilities.

Potential contents:

```text
Handle<T>
Result<T>
Error
UUID / stable identifiers
Span
SmallVector wrappers if required
Hash utilities
serialization primitives
math-independent utility types
```

## May depend on

- C++ standard library

## Must not depend on

- Rendering
- QHWI
- Task system
- Scene system
- GPU APIs
- MCP
- Application code

`core` should remain extremely small.

---

# 5. diagnostics

## Responsibility

Common logging, assertions, instrumentation interfaces, and diagnostic events.

Possible API:

```cpp
LogInfo(...)
LogWarning(...)
LogError(...)

ASSERT(...)
VERIFY(...)

DiagnosticEvent
DiagnosticSink
```

Later it may expose tracing hooks for:

- CPU tasks
- GPU tasks
- Memory allocations
- Streaming
- MCP commands

The diagnostics module should define interfaces, not visualization.

## May depend on

```text
core
```

## Must not depend on

- Renderer
- Scene
- Task executors
- QHWI
- Editor

---

# 6. task-core

This is one of the most important modules in the project.

## Responsibility

Represent dependency graphs and generic work.

It owns:

```text
TaskId
TaskHandle
TaskNode
TaskGraph
DependencyEdge
TaskState
TaskResult
GraphValidation
CycleDetection
TopologicalOrdering
```

Possible public concepts:

```cpp
class TaskGraph;
class TaskBuilder;

struct TaskHandle;

enum class TaskState {
    Created,
    Initialized,
    Ready,
    Running,
    Completed,
    Failed,
    Cancelled
};
```

## task-core does NOT execute threads

Execution policy belongs elsewhere.

This makes `task-core` usable for:

- single-threaded workloads
- thread pools
- GPU scheduling
- distributed tasks
- offline asset processing

## May depend on

```text
core
diagnostics
```

## Must not depend on

```text
task-executors
rhi
render-graph
scene-core
renderer
QHWI
```

This rule is permanent.

---

# 7. task-executors

## Responsibility

Execute generic task graphs.

Initial executors:

```text
SequentialExecutor
ThreadPoolExecutor
```

Future executors may include:

```text
FiberExecutor
DistributedExecutor
JobSystemExecutor
```

Possible interface:

```cpp
class ITaskExecutor {
public:
    virtual TaskExecutionResult Execute(
        const TaskGraph& graph,
        TaskExecutionContext& context) = 0;
};
```

## Owns

- Worker threads
- Work queues
- Scheduling policies
- Dependency readiness tracking
- Failure propagation
- Cancellation handling

## May depend on

```text
core
diagnostics
task-core
```

## Must not depend on

```text
rhi
render-graph
renderer
scene-core
QHWI
```

---

# 8. asset-core

## Responsibility

Represent assets independently from rendering.

Asset types may include:

```text
MeshAsset
TextureAsset
MaterialAsset
AnimationAsset
SkeletonAsset
SceneAsset
```

The asset system owns:

- Asset identifiers
- Asset metadata
- Dependency tracking
- Loading state
- Import state
- Source path information
- Asset handles

It does not own GPU resources.

For example:

```cpp
AssetHandle<MeshAsset>
```

must not imply the existence of a GPU vertex buffer.

## May depend on

```text
core
diagnostics
```

## Must not depend on

```text
renderer
rhi
render-graph
QHWI
```

---

# 9. scene-core

## Responsibility

Own the authoritative scene representation.

Potential components:

```text
Entity
Transform
Hierarchy
MeshReference
MaterialReference
Camera
Light
AnimationReference
BoundingVolume
StreamingMetadata
```

This module owns logical scene state.

It does not own rendering pipelines or GPU command recording.

Possible API:

```cpp
EntityId CreateEntity();

void SetTransform(
    EntityId entity,
    const Transform& transform);

SceneQueryResult Query(...);
```

## May depend on

```text
core
diagnostics
asset-core
```

Potentially later:

```text
task-core
```

but only if scene processing truly benefits from generic task descriptions.

## Must not depend on

```text
renderer
render-graph
QHWI
mcp-server
editor
```

---

# 10. rhi

## Responsibility

Provide the engine-facing graphics hardware abstraction.

The public RHI API should expose concepts such as:

```text
Device
Queue
CommandList
Buffer
Texture
Sampler
Shader
Pipeline
Descriptor
Fence
Semaphore
AccelerationStructure
Swapchain
```

The RHI API must not expose rendering-engine concepts such as:

```text
ShadowPass
GBuffer
AmbientOcclusion
Material
Scene
```

## Important

The public `rhi` module should not expose QHWI types directly.

For example, this should be avoided:

```cpp
qhwi::Texture* GetTexture();
```

Prefer:

```cpp
RHITextureHandle
```

The QHWI adapter converts between engine RHI handles and QHWI objects.

This prevents QHWI from leaking throughout the engine.

## May depend on

```text
core
diagnostics
```

## Must not depend on

```text
renderer
render-graph
scene-core
engine-runtime
```

---

# 11. qhwi integration

Located under:

```text
integrations/qhwi
```

## Responsibility

Implement the `rhi` interfaces using QHWI.

Conceptually:

```text
IRHIDevice
       ↑
QHWIDevice
```

The module owns:

```text
QHWI initialization
backend selection
native resource translation
QHWI command submission
QHWI synchronization
QHWI-specific feature detection
```

## May depend on

```text
rhi
core
diagnostics
QHWI
```

## Must not depend on

```text
renderer
scene-core
mcp-server
```

This isolates QHWI from the rest of the engine.

---

# 12. gpu-memory

## Responsibility

Manage engine-level GPU memory policy.

This includes:

```text
GPU heaps
placed resources
transient allocations
persistent allocations
upload buffers
readback buffers
frame retirement
allocation statistics
memory budgets
```

The exact low-level implementation may delegate to QHWI or underlying allocators where appropriate.

However, artEngine still owns its policy.

For example:

```text
Transient resource lifetime analysis
Memory budget policy
Streaming eviction policy
Graph aliasing decisions
```

must not live entirely inside QHWI.

## May depend on

```text
core
diagnostics
rhi
```

## Must not depend on

```text
renderer
scene-core
mcp-server
```

---

# 13. render-graph

The render graph is a client of both the generic task concepts and GPU infrastructure.

## Responsibility

Represent GPU work and logical GPU resources.

Owns:

```text
RenderTask
RenderGraph
RenderGraphBuilder
ResourceHandle
ResourceVersion
ResourceAccess
BarrierPlan
ResourceLifetime
GraphCompilation
ExecutionPlan
```

Example:

```cpp
auto depth = graph.CreateTexture(depthDesc);

graph.AddTask("DepthPrepass")
    .Write(depth)
    .Execute(...);
```

The graph compiler determines:

```text
dependency ordering
resource states
resource versions
barriers
transient lifetimes
aliasing candidates
queue assignments
```

## May depend on

```text
core
diagnostics
task-core
rhi
gpu-memory
```

## Must not depend on

```text
scene-core
renderer features
MCP
editor
```

The render graph must not know what a shadow map means.

It only knows that tasks read and write resources.

---

# 14. renderer

## Responsibility

Implement rendering features.

Examples:

```text
Depth prepass
Opaque rendering
PBR lighting
Shadows
AO
Reflections
Post-processing
Temporal upscaling
Tone mapping
```

The renderer uses the render graph.

Example:

```text
ShadowFeature
    ↓
RenderGraphBuilder

GTAOFeature
    ↓
RenderGraphBuilder
```

The renderer should never manually orchestrate raw synchronization if the render graph can express it.

## May depend on

```text
core
diagnostics
asset-core
scene-core
rhi
gpu-memory
render-graph
engine-command
```

Potentially:

```text
animation
neural-runtime
```

through explicit interfaces.

## Must not depend on

```text
mcp-server
editor
```

---

# 15. animation

## Responsibility

Own animation evaluation.

Includes:

```text
AnimationClip
AnimationPlayer
SkeletonPose
AnimationBlend
MorphWeights
SkinningData
```

GPU skinning may produce tasks consumed by `render-graph`.

CPU animation evaluation may use `task-core`.

## May depend on

```text
core
diagnostics
asset-core
scene-core
task-core
```

GPU-specific implementation may additionally depend on:

```text
rhi
render-graph
```

If necessary, split animation into:

```text
animation-core
animation-render
```

rather than contaminating the base animation module.

This split should be used if GPU code starts dominating the module.

---

# 16. world-streaming

## Responsibility

Determine which parts of a world should be resident.

Owns:

```text
WorldCell
StreamingState
StreamingRequest
ResidencyRequest
LODSelection
StreamingPriority
```

World streaming decides:

> What should be loaded?

It does not decide:

> How should this mesh be rendered?

## May depend on

```text
core
diagnostics
asset-core
scene-core
task-core
```

May interact with:

```text
gpu-memory
```

through a residency interface rather than direct ownership.

## Must not depend on

```text
renderer feature implementations
mcp-server
editor
```

---

# 17. neural-runtime

## Responsibility

Provide hardware-independent neural execution.

Concepts:

```text
NeuralModel
Tensor
TensorDescriptor
InferenceRequest
InferenceBackend
InferenceResult
NeuralCapability
```

Potential backends:

```text
ONNX Runtime
DirectML
TensorRT
OpenVINO
Vendor NPU provider
GPU compute
CPU fallback
```

## Important architecture rule

Neural execution must not be tied directly to QHWI.

For example:

```text
NeuralRuntime
    ├── GPU backend
    ├── NPU backend
    └── CPU backend
```

Only the GPU interoperability layer should communicate with RHI resources.

## May depend on

```text
core
diagnostics
task-core
```

Optional GPU bridge:

```text
neural-rhi-interop
```

may depend on:

```text
rhi
```

---

# 18. engine-command

This module is critical for MCP integration.

## Responsibility

Define validated engine operations.

Example command types:

```text
ImportSceneCommand
CreateEntityCommand
CreateMaterialMatrixCommand
SetRenderFeatureCommand
SetCameraCommand
CaptureFrameCommand
```

Possible interface:

```cpp
struct EngineCommand {
    CommandId id;
};

CommandResult Execute(
    EngineRuntime& runtime,
    const EngineCommand& command);
```

Commands should support:

```text
validation
execution
error reporting
transactions
undo metadata
serialization
```

## Important rule

The editor and MCP server use the same command system.

This prevents separate control paths from developing.

## May depend on

```text
core
diagnostics
asset-core
scene-core
```

Command declarations should preferably depend on interfaces rather than renderer internals.

---

# 19. engine-runtime

## Responsibility

Compose the engine's systems.

Owns system instances such as:

```text
Scene
AssetRegistry
TaskExecutor
RHIDevice
GPUAllocator
RenderGraphRuntime
Renderer
AnimationSystem
StreamingSystem
NeuralRuntime
CommandDispatcher
```

This is where the engine becomes an actual application runtime.

It handles:

```text
startup
shutdown
frame lifecycle
system coordination
configuration
```

Example:

```cpp
class EngineRuntime {
public:
    void Initialize();
    void Tick();
    void Render();
    void Shutdown();
};
```

## Important

`EngineRuntime` may depend on most engine modules.

Those modules must not depend back on `EngineRuntime`.

---

# 20. mcp-server

## Responsibility

Expose selected engine commands and inspection APIs through MCP.

Example mappings:

```text
MCP scene.import
        ↓
ImportSceneCommand

MCP render.set_feature
        ↓
SetRenderFeatureCommand
```

The MCP server should perform:

```text
schema validation
authentication if required
permission checks
argument parsing
result serialization
```

Then forward validated operations to the engine command queue.

## May depend on

```text
core
diagnostics
engine-command
```

It may communicate with `engine-runtime` through a narrow command-dispatch interface.

## Must not directly depend on

```text
QHWI
render-graph internals
gpu-memory internals
renderer private classes
```

---

# 21. editor

## Responsibility

Human-facing development interface.

Potential tools:

```text
Scene hierarchy
Inspector
Material editor
Render graph viewer
Profiler
Resource viewer
Feature selector
MCP activity inspector
```

The editor should behave like another engine client.

When the editor changes a setting:

```text
Editor
   ↓
EngineCommand
   ↓
EngineRuntime
```

Avoid:

```text
Editor
   ↓
RendererPrivateObject
```

This ensures LLM control and human control operate through the same system.

---

# 22. Dependency Graph

The intended dependency direction is approximately:

```text
core
│
├── diagnostics
│
├── task-core
│   └── task-executors
│
├── asset-core
│   └── scene-core
│
├── rhi
│   ├── qhwi-adapter
│   └── gpu-memory
│
├── render-graph
│
├── animation
├── world-streaming
├── neural-runtime
├── engine-command
│
└──────────────┐
               ↓
            renderer
               ↓
         engine-runtime
          /     |      \
      editor   cli   mcp-server
```

This diagram is conceptual.

CMake targets will enforce the actual dependency graph.

---

# 23. CMake Target Rules

Every module should become an explicit CMake target.

Example:

```cmake
add_library(art_task_core ...)
add_library(art_task_executors ...)
add_library(art_rhi ...)
add_library(art_gpu_memory ...)
add_library(art_render_graph ...)
```

Dependencies must be declared using:

```cmake
target_link_libraries(...)
```

This gives us a machine-readable dependency graph.

Private implementation dependencies should use:

```cmake
PRIVATE
```

Public API dependencies should use:

```cmake
PUBLIC
```

Incorrect layering should therefore appear directly in build definitions.

---

# 24. Public vs Private Headers

Each library should use:

```text
module/
    include/
        art/
            module/
                PublicHeader.hpp

    src/
        PrivateHeader.hpp
        Implementation.cpp
```

Only files under `include/` are part of the module contract.

Other modules must never include files from:

```text
src/
```

---

# 25. Ownership Rules

Every resource must have one clear owner.

Examples:

| Resource | Owner |
|---|---|
| Task nodes | TaskGraph |
| Worker threads | TaskExecutor |
| Asset metadata | AssetRegistry |
| Entities | Scene |
| GPU device | Engine runtime / RHI |
| GPU heap | GPU memory manager |
| Logical graph texture | RenderGraph |
| Physical texture | RHI / GPU memory |
| Material definition | Asset system / renderer material layer |
| Animation state | Animation system |
| Streaming decisions | World-streaming |
| Neural model | Neural runtime |
| MCP connection | MCP server |

Cross-module users receive handles or references.

They do not silently acquire ownership.

---

# 26. Handle Policy

Prefer typed handles.

Example:

```cpp
template<typename T>
struct Handle {
    uint32_t index;
    uint32_t generation;
};
```

Possible types:

```cpp
EntityHandle
AssetHandle<MeshAsset>
TextureHandle
BufferHandle
MaterialHandle
TaskHandle
```

Generational handles should protect against stale references where appropriate.

Avoid using raw pointers as persistent cross-module identifiers.

---

# 27. Error Handling

Module boundaries should return explicit errors.

Example:

```cpp
Result<TextureHandle> CreateTexture(...);
```

Rather than:

```cpp
TextureHandle CreateTexture(...); // silently invalid
```

Expected error categories:

```text
InvalidArgument
Unsupported
OutOfMemory
NotFound
DeviceLost
ImportFailed
DependencyFailed
PermissionDenied
```

Fatal assertions should be reserved for programmer errors.

Runtime failures must be reportable.

---

# 28. Threading Rules

Thread safety must be explicit.

Each public API should fall into one category:

```text
Thread-safe
Main-thread only
Render-thread only
Worker-thread safe
Externally synchronized
```

No API should have undocumented threading assumptions.

The MCP server must never directly mutate engine structures from its networking thread.

---

# 29. External Dependency Policy

Third-party libraries should enter the architecture through defined integration points.

Examples:

```text
QHWI
glTF importer
ONNX Runtime
shader compiler
compression libraries
```

Avoid exposing third-party types through public engine APIs unless there is a strong reason.

Bad:

```cpp
cgltf_data* Scene::GetSource();
```

Better:

```cpp
SceneAssetHandle Scene::GetSourceAsset();
```

---

# 30. Module Reuse Tests

Some modules must prove independent reuse.

## task-core

Must build in an executable containing no renderer code.

## asset-core

Must support a command-line asset inspection tool.

## scene-core

Must support a headless scene manipulation test.

## neural-runtime

Eventually must support a standalone inference example.

## engine-command

Must support commands through a CLI without MCP.

These examples serve as architectural tests.

---

# 31. Forbidden Dependency Tests

The build should eventually enforce rules such as:

```text
task-core MUST NOT link art_rhi
task-core MUST NOT link art_renderer

scene-core MUST NOT link art_renderer

engine-command MUST NOT link qhwi

mcp-server MUST NOT link art_qhwi
```

We can later add automated CMake dependency validation.

---

# 32. Initial Module Interfaces

The first implementation milestone should concentrate only on:

```text
core
diagnostics
task-core
task-executors
```

The initial API should be kept deliberately small.

We should not pre-build abstractions for every future subsystem.

Only interfaces required by current milestone acceptance tests should be introduced.

---

# 33. ARC-002 Acceptance Criteria

- Every module has an explicit responsibility and dependency direction.
- Generic tasks remain independent of rendering.
- QHWI is isolated behind RHI interfaces.
- MCP uses the shared command queue.
- Ownership, errors, and threading are documented.
- Independent reuse and forbidden dependency checks are planned.

Editorial note: the conversation retrieval ended during section 33. The criteria above reconstruct that incomplete closing section from the preceding contract; sections 1–32 preserve the retrieved text.
