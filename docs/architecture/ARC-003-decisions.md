# ARC-003 — Initial architecture decision register

Issue: ARC-003. Priority: P0. Milestone: M0. Status: Documentation complete; decisions have the individual statuses below. Depends on ARC-001 and ARC-002.

## Purpose

Record the initial decisions needed before repository scaffolding and the reusable task implementation. Preserve lower-layer independence, explicit ownership and replaceable adapters.

| ADR | Decision | Status |
|---|---|---|
| [ADR-001](../adr/ADR-001-cpp-language.md) | C++ language version | Accepted baseline from conversation |
| [ADR-002](../adr/ADR-002-build-system.md) | Build system | Accepted baseline from conversation |
| [ADR-003](../adr/ADR-003-generic-tasks.md) | Generic task architecture | Accepted baseline from conversation |
| [ADR-004](../adr/ADR-004-provisional-qhwi.md) | QHWI as provisional RHI | Provisional; validation required |
| [ADR-005](../adr/ADR-005-handles-ownership.md) | Handle and ownership model | Accepted baseline from conversation |
| [ADR-006](../adr/ADR-006-error-handling.md) | Error handling strategy | Accepted baseline from conversation |
| [ADR-007](../adr/ADR-007-testing-framework.md) | Testing framework | Accepted: Catch2 3.16.0, TEST-001 |
| [ADR-008](../adr/ADR-008-third-party-policy.md) | Third-party dependency policy | Accepted baseline from conversation |
| [ADR-009](../adr/ADR-009-native-d3d12-backend.md) | Native D3D12 backend | Accepted replacement for failed QHWI adoption gate |

Accepted baselines reflect the retrieved conversation's defaults; they do not claim a new stakeholder approval. Catch2 was initially a proposal and is now accepted by TEST-001 with a pinned archive and retained license. QHWI remains provisional and has no claimed verified capabilities.

## Cross-cutting constraints

C++20 uses the core Result type. CMake exposes independently buildable targets and enforces allowed edges. Generic graph description stays free of executors/GPU concepts. Generational identity never implies ownership. RHI abstractions and command schemas expose no QHWI types. Runtime supplies concrete command handlers behind dispatch interfaces. CPU neural execution remains possible without a graphics stack.

## Acceptance criteria

- All eight records contain context, decision, alternatives, consequences and validation evidence requirements.
- Proposed/provisional choices are visible and have follow-up tickets.
- No decision introduces an upward dependency or conflates logical resources with physical memory.
- README and backlog link to the register; implementation starts with ARC-004, not GPU features.

## Unresolved items

Compiler/CMake minimums, QHWI source/revision/license/platforms, glTF importer, math/shader tools, deployment transport and neural provider selection require implementation-time evidence. Additional ADRs may resolve them; this baseline does not invent those facts.
