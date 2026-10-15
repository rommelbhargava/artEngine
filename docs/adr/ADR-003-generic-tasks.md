# ADR-003 — Generic task architecture

Status: Accepted baseline from conversation. Date: 2026-10-13. Owner: architecture role (unassigned). Scope: initial artEngine baseline.

## Context

A renderer-independent task model must also work for asset, animation, neural and offline workloads.

## Decision

Separate task-core graph descriptions/validation from task-executors execution policy. Start with sequential execution, then a thread pool. GPU resource declarations belong to render-graph.

## Alternatives

Embedding GPU resources or worker pools in task-core would prevent reuse. A fixed renderer pipeline would prevent feature composition.

## Consequences and constraints

Lifecycle hooks and exact API remain M1 design work. Initial semantics: initialize once, execute after successful prerequisites, clean up every successfully initialized node once. Cancellation is cooperative, with explicit outcomes for blocked dependents; independent branches may continue under a documented policy.

## Acceptance evidence

Empty/chain/diamond/cycle graphs, initialization failure, execution failure, cleanup and cancellation tests pass in a standalone non-graphics executable.

## Change policy

A change requires a superseding ADR, impact on module contracts and backlog dependencies, and recorded validation. Documentation status is not implementation completion.

[Decision register](../architecture/ARC-003-decisions.md) · [Backlog](../../TASKS.md)

TG-001 implements the graph description and validation portion; see [API contract](../../libs/task-core/README.md). Execution lifecycle evidence remains pending under TG-002/TG-003.

TG-002 implements synchronous caller-thread execution with independent-branch continuation and reverse cleanup after execution. See the [executor contract](../../libs/task-executors/README.md). Parallelism and cooperative cancellation remain TG-003.

TG-003 implements a bounded per-run worker pool with cooperative stop tokens. Workers join before caller-thread reverse-topological cleanup. See the executor contract for cancellation states, thread affinity and failure semantics.
