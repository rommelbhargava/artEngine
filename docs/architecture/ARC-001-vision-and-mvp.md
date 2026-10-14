# artEngine — Vision and MVP Contract

## Status

**Issue:** ARC-001  
**Priority:** P0  
**Milestone:** M0 — Architecture Foundation  
**Status:** Ready for implementation planning

---

# 1. Product Vision

artEngine is a modular real-time rendering engine built around a reusable task-based execution architecture.

The engine should support modern rendering techniques, large scenes, animation, neural workloads, and external control through structured APIs such as MCP.

The engine must not become a monolithic renderer.

Major systems must be independently reusable wherever practical.

The core architectural principle is:

> Systems describe work, resources, dependencies, and capabilities. The engine determines how that work is scheduled and executed.

Rendering features such as shadows, ambient occlusion, upscaling, denoising, animation, streaming, and neural inference should be represented as composable systems rather than hard-coded stages in a fixed pipeline.

---

# 2. Primary Goals

artEngine will be designed around the following goals.

## 2.1 Modular architecture

Major systems should be separately buildable libraries.

Initial module targets:

```text
task-core
task-executors

rhi
gpu-memory
render-graph

asset-core
scene-core

renderer
animation
world-streaming
neural-runtime

engine-api
mcp-server

editor
benchmark
examples
```

Dependencies must flow in one direction.

Low-level reusable libraries must never depend on higher-level engine modules.

For example:

```text
task-core
   ↑
task-executors
   ↑
render-graph
   ↑
renderer
```

`task-core` must not know that rendering exists.

---

# 3. Reusable Task System

The first major technical foundation of artEngine will be a reusable task system.

The task system must support workloads unrelated to graphics.

Potential uses include:

- Rendering
- Asset processing
- Animation evaluation
- Scene processing
- Neural inference pipelines
- Build pipelines
- Simulation
- Background streaming
- Offline processing

The task system must therefore contain no dependencies on:

- QHWI
- Vulkan
- DirectX
- GPU resources
- Materials
- Textures
- Cameras
- Rendering concepts

GPU-specific behavior belongs in `render-graph`.

---

# 4. Task Lifecycle

Tasks will initially follow a lifecycle resembling:

```cpp
Initialize()
Execute()
Shutdown()
```

The exact API will be defined during M1.

The task system must support:

- Task identifiers
- Dependencies
- Initialization
- Execution
- Completion
- Failure
- Cancellation semantics
- Error propagation
- Cycle detection
- Sequential execution
- Parallel execution
- Instrumentation

Tasks may eventually expose metadata such as:

```text
name
category
priority
estimated_cost
debug_label
dependencies
execution_domain
```

The generic task system must not interpret rendering-specific metadata.

---

# 5. GPU Render Graph

The GPU render graph will be built on top of the generic task infrastructure.

Render tasks will declare resource usage.

Example:

```text
TemporalUpscale

Reads:
    HDRColor
    Depth
    MotionVectors
    Exposure
    PreviousUpscaledColor

Writes:
    UpscaledHDRColor
```

The render graph will determine:

- Task dependencies
- Resource dependencies
- Resource lifetime
- Resource transitions
- GPU barriers
- Resource allocation
- Transient resource reuse
- Queue synchronization
- Execution order

The long-term graph may schedule work across:

```text
Graphics Queue
Compute Queue
Copy Queue
External Neural Execution
```

Multi-queue execution is not required for the first MVP.

---

# 6. Render Hardware Interface

QHWI is the provisional RHI for artEngine.

It will undergo a dedicated validation milestone before becoming a permanent architectural dependency.

QHWI should provide the graphics abstraction while artEngine remains responsible for:

- Render graph
- Resource lifetime analysis
- Engine-level resource management
- Rendering features
- Scene management
- Streaming
- Neural inference
- MCP integration

QHWI must be isolated behind the GPU-facing modules.

The following modules must not directly depend on QHWI:

```text
task-core
asset-core
scene-core
engine-api
mcp protocol definitions
```

---

# 7. Resource Architecture

Resources must be separated into logical and physical concepts.

The engine will distinguish between:

### Logical resources

Examples:

```text
DepthBuffer
MotionVectors
HDRColor
ShadowMask
AmbientOcclusion
UpscaledColor
```

### Physical resources

Examples:

```text
GPU heap allocation
placed image
placed buffer
texture allocation
upload allocation
readback allocation
```

The render graph will operate primarily on logical resource handles.

The resource allocator will map logical resources onto physical memory.

This enables future support for:

- Placed resources
- Resource aliasing
- Transient memory
- Memory budgeting
- Residency management
- Streaming
- Virtual resources

---

# 8. Scene Architecture

The engine will distinguish between:

## Authoritative Scene

Contains persistent game/world information.

Examples:

- Entities
- Transforms
- Hierarchy
- Materials
- Lights
- Cameras
- Animation state
- Asset references

## Render Scene

Contains optimized structures used by rendering.

Examples:

- Instance buffers
- Material buffers
- Mesh references
- Transform buffers
- Bounding volumes
- Visibility metadata
- Acceleration structure references

The renderer must not require direct traversal of the authoritative scene every frame.

---

# 9. Rendering Feature System

Rendering algorithms must be selectable implementations of logical rendering features.

Example:

```text
AmbientOcclusion
    Off
    SSAO
    GTAO
    RayTracedAO
    NeuralAO
```

Example:

```text
Shadows
    Off
    ShadowMap
    CascadedShadowMap
    VirtualShadowMap
    RayTracedShadows
```

Consumers should depend on logical outputs rather than specific implementations.

For example:

```text
Lighting
    reads AmbientOcclusionResult
```

Lighting should not care whether that result came from GTAO or ray tracing.

This is required for runtime feature switching and MCP control.

---

# 10. Material System

The initial material system will use a physically based BRDF.

Initial baseline:

- Metallic
- Roughness
- Base color
- Normal maps
- Occlusion
- Emissive
- Alpha modes

The initial BRDF target is:

```text
Cook-Torrance
GGX normal distribution
Smith geometry term
Schlick Fresnel
```

Future material extensions may include:

- Clearcoat
- Sheen
- Transmission
- IOR
- Anisotropy
- Subsurface scattering
- Iridescence
- Volume absorption
- Displacement

The architecture must allow these extensions without rewriting the material system.

---

# 11. Lighting

Initial lighting support:

```text
Directional lights
Point lights
Spot lights
Image-based lighting
```

Future systems may include:

```text
Area lights
Clustered lighting
Ray-traced lighting
Global illumination
Radiance caches
Neural lighting approximations
```

---

# 12. Animation

Animation is part of the core engine roadmap.

Initial support will include:

- Transform animation
- Skeletal animation
- GPU skinning
- Animation clips
- Animation blending
- Morph targets
- Previous-frame transforms

Future support may include:

- State machines
- IK
- Retargeting
- Motion matching
- Neural animation
- GPU animation evaluation

---

# 13. Large World Support

artEngine should eventually handle scenes substantially larger than GPU and system memory.

Large-world architecture will include:

- World partitioning
- Streaming
- Hierarchical LOD
- Camera-relative rendering
- Double-precision world coordinates
- GPU-driven visibility
- Geometry streaming
- Texture streaming
- Resource residency
- Predictive loading

Large-world support is not part of the first MVP.

The architecture must avoid decisions that make it impossible later.

---

# 14. Neural Runtime

Neural computation will be a separate subsystem.

It must not be tightly coupled to the renderer.

Conceptual architecture:

```text
neural-runtime

    model registry
    execution providers
    tensor resources
    synchronization
    profiling
```

Potential execution targets:

```text
GPU
NPU
CPU
```

Potential workloads:

- Neural denoising
- Neural upscaling
- Neural texture reconstruction
- Neural animation
- Neural materials
- Neural geometry
- Frame generation
- Learned radiance caching

The engine must measure total cost including memory transfers.

A neural algorithm must not automatically be considered faster simply because it runs on an NPU.

---

# 15. Engine Command API

The engine will expose a structured command layer.

Examples:

```text
scene.import
scene.create_object
scene.delete_object

material.create
material.set

render.set_feature
render.set_technique

camera.move
camera.look_at

animation.play

profile.capture
capture.screenshot
```

This command layer must be usable without an LLM.

Possible clients include:

```text
Editor
CLI
Tests
Scripts
MCP server
Automation
```

MCP is therefore an adapter to the engine command system.

It is not the engine command system itself.

---

# 16. MCP and LLM Integration

The engine will expose selected capabilities through MCP.

An LLM should be able to request operations such as:

> Import DowntownWest glTF and create a grid of cubes showing different metallic and roughness values.

The LLM should not generate arbitrary C++ and inject it into the running engine.

Instead, it should invoke validated commands.

A possible execution sequence:

```text
scene.import("downtownwest.gltf")

scene.create_material_matrix(
    primitive = cube,
    rows = 5,
    columns = 5,
    row_parameter = metallic,
    column_parameter = roughness
)

render.set_feature(
    shadows = enabled,
    technique = cascaded
)

render.set_feature(
    ambient_occlusion = enabled,
    technique = gtao
)
```

Every operation must return structured results.

---

# 17. MCP Safety Requirements

External control must support:

- Argument validation
- Capability discovery
- Restricted file access
- Transactions
- Undo
- Error reporting
- Permission boundaries
- Deterministic command replay where practical

MCP commands must never mutate the scene directly from networking threads.

Commands must enter the engine through a controlled command queue.

---

# 18. Initial MVP

The first useful end-to-end artEngine demonstration will be:

> Launch artEngine, import a glTF scene, render it using physically based materials, create a configurable matrix of PBR material cubes through the engine command API, and change supported rendering features without restarting the application.

The MVP should demonstrate architecture rather than visual complexity.

The initial scene should support:

```text
glTF geometry
glTF materials
camera
directional light
point light
spot light
depth
opaque rendering
basic shadows
ambient occlusion
tone mapping
presentation
```

---

# 19. MVP Demo Scenario

A concrete demo command might be:

> Import DowntownWest. Add a 5 × 5 matrix of cubes in front of the camera. Vary metallic from 0 to 1 vertically and roughness from 0 to 1 horizontally. Enable cascaded shadows and GTAO.

Expected engine behavior:

1. Import the glTF scene.
2. Resolve asset dependencies.
3. Create one cube mesh.
4. Create 25 instances.
5. Create the required material instances.
6. Position cubes into a matrix.
7. Synchronize the render scene.
8. Configure the render feature registry.
9. Recompile the affected render graph.
10. Render the result.
11. Return scene identifiers and diagnostics.

---

# 20. MVP Architectural Proofs

The MVP must prove all of the following.

### Task system independence

`task-core` can be compiled and used by an application with no rendering dependencies.

### RHI isolation

Changing the RHI implementation must not require modifications to:

```text
task-core
scene-core
asset-core
engine-api
```

### Feature modularity

At least one rendering feature can switch implementation at runtime.

Example:

```text
AO:
Off → SSAO → GTAO
```

### Scene command abstraction

The material cube matrix can be created through the command API rather than editor-specific code.

### Resource ownership

Logical render resources have documented ownership and lifetime.

### Testing

Core components have automated tests.

---

# 21. Explicit MVP Non-Goals

The following are intentionally excluded from the first MVP:

- Massive-world streaming
- Virtual texturing
- Virtualized geometry
- Neural rendering
- NPU execution
- Hardware ray tracing
- Full animation system
- Multiplayer/networking
- Physics
- Audio
- Gameplay framework
- Complete editor
- Multiple RHI implementations written by us
- Async compute optimization
- Multi-GPU
- Path tracing
- Production-quality global illumination

These are deferred, not abandoned.

---

# 22. Engineering Rules

## Rule 1 — No upward dependencies

Low-level modules cannot depend on higher-level systems.

## Rule 2 — Prefer handles over raw ownership

Cross-module references should generally use stable handles.

## Rule 3 — Explicit lifetime

Ownership and destruction must be obvious.

## Rule 4 — No global rendering state

Rendering configuration belongs in explicit engine/render contexts.

## Rule 5 — Capability-driven features

Rendering features query hardware capabilities.

They do not assume support.

## Rule 6 — Tests before optimization

Correct single-threaded behavior comes before advanced scheduling.

## Rule 7 — Measure performance

Optimization decisions must use profiler data.

## Rule 8 — Keep external libraries replaceable

Third-party dependencies should be wrapped only where replacement is reasonably valuable.

## Rule 9 — Renderer is a client of infrastructure

The renderer must consume:

```text
task system
RHI
resource manager
scene
```

It must not own them.

## Rule 10 — MCP is an adapter

Removing MCP must not remove engine functionality.

---

# 23. Success Criteria for ARC-001

ARC-001 is accepted when the project agrees that:

- artEngine is modular by design.
- `task-core` is independently reusable.
- GPU-specific work belongs outside `task-core`.
- QHWI is provisional pending validation.
- Scene and render-scene representations are separate.
- Rendering algorithms are represented as selectable features.
- Engine commands exist independently from MCP.
- MCP exposes validated commands rather than arbitrary code execution.
- Neural execution is independent from the graphics RHI.
- Large-world requirements influence architecture but do not block the MVP.
- The first MVP is explicitly defined.
- The first MVP's non-goals are explicitly defined.

---

# 24. Milestone Gate

ARC-001 does not pass because documentation exists.

It passes when subsequent architectural decisions can be evaluated against this document.

Whenever a proposed implementation creates ambiguity, ask:

> Does this preserve the modularity, ownership, and replaceability defined by ARC-001?

If not, the implementation must either change or an Architecture Decision Record must explicitly justify changing this contract.

---

# Decision

**ARC-001 establishes the initial architectural contract for artEngine.**

The next ticket is:

**ARC-002 — Define module boundaries, dependency rules, public interfaces, and ownership.**
