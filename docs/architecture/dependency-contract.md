# Dependency contract and clarifications

ARC-001 and ARC-002 remain the architectural baseline. This document resolves illustrative pseudocode and optional edges without weakening the contract.

## Allowed edges

- **core** → standard library.
- **diagnostics** → core.
- **task-core** → core, diagnostics.
- **task-executors** → core, diagnostics, task-core.
- **asset-core** → core, diagnostics.
- **scene-core** → core, diagnostics, asset-core.
- **rhi** → core, diagnostics.
- **gpu-memory** → core, diagnostics, rhi.
- **render-graph** → core, diagnostics, task-core, rhi, gpu-memory.
- **engine-command** → core, diagnostics, asset-core, scene-core.
- **renderer** → core, diagnostics, asset-core, scene-core, rhi, gpu-memory, render-graph, engine-command.
- **animation** → core, diagnostics, asset-core, scene-core, task-core.
- **world-streaming** → core, diagnostics, asset-core, scene-core, task-core.
- **neural-runtime** → core, diagnostics, task-core.
- **engine-runtime** → core, diagnostics, task-core, task-executors, asset-core, scene-core, rhi, gpu-memory, render-graph, engine-command, renderer; optional animation, world-streaming, neural-runtime.
- **qhwi-adapter** → core, diagnostics, rhi; pinned external QHWI.
- **mcp-server** → core, diagnostics, engine-command; narrow dispatch interface.
- **asset-importers** → core, diagnostics, asset-core; pinned importer libraries.
- **editor** → engine-runtime, engine-command; public diagnostics/inspection interfaces.
- **viewer** → engine-runtime, engine-command; selected backend adapter at composition root.
- **benchmark** → engine-runtime, engine-command, diagnostics; standalone task-executors configurations.
- **cli** → engine-command; engine-runtime for execution, asset-core/importers for inspection modes.

Arrows mean consumer depends on provider. These are an allowlist; link only what an actual implementation needs. Applications/integrations are composition or adapter targets, not an excuse for upward edges. CI must inspect both transitive link closure and header includes; PRIVATE alone cannot prevent architecture violations.

## Layer exceptions clarified

diagnostics is grouped with core in layer 0 but may depend on core as ARC-002 states. Optional animation GPU code depends on layer-4 render-graph through a separate animation-render target, never through the base animation target. Likewise neural-rhi-interop is separate. These edges require an acyclic target graph.

engine-command declares schemas and a narrow dispatch contract. The ARC-002 example referencing EngineRuntime is conceptual: concrete runtime handlers live in engine-runtime, so engine-command never includes or links engine-runtime. The early name engine-api is fulfilled by engine-command plus runtime public dispatch/inspection APIs; no duplicate engine-api directory is required.

Runtime consumes an injected RHI device/factory. Application composition roots select qhwi-adapter; core runtime logic does not include QHWI. mcp-server receives the dispatch interface rather than private runtime objects. world-streaming requests residency through an interface while GPU memory retains allocation ownership.

## Review checklist

Every target change documents public/private links, owner, destruction/completion point, thread affinity and error behavior. Standalone task, asset, scene, command and neural builds prove reuse. Forbidden closures include task-core → RHI/renderer/QHWI; scene-core → renderer; engine-command → runtime/QHWI; MCP → adapter/private renderer. No module may include another module's src headers.

## Scope and open decisions

QHWI source identity, revision, license, backend capability and supported platform matrix remain unverified. No claimed QHWI behavior appears in this package. Test-framework choice and tool minimum versions remain proposed until their ADR acceptance work is complete.

## TEST-002 enforcement

The reviewed allowlist is now represented in [modules.json](modules.json) and checked against actual CMake target links and first-party headers. See [enforcement](enforcement.md) for expression/include conventions and standalone reuse checks.
