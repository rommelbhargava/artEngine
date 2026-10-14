# ADR-005 — Handle and ownership model

Status: Accepted baseline from conversation. Date: 2026-10-13. Owner: architecture role (unassigned). Scope: initial artEngine baseline.

## Context

Stale references and ambiguous destruction are costly across CPU tasks, scenes and GPU work.

## Decision

Use typed index/generation handles for persistent cross-module references. Each pool/registry has one owner and validates handle domain, index and generation. Handles do not acquire ownership. Use RAII for owning objects and explicit leases for async retention.

## Alternatives

Persistent raw pointers obscure lifetime. Shared ownership everywhere hides cycles and retirement. Both may remain local implementation tools with explicit justification.

## Consequences and constraints

Pool domain identity must be validated or encoded; index/generation alone cannot distinguish registries. Define generation overflow behavior (retire slot or fail allocation) before implementation. Stable serialized IDs are distinct from transient pool handles. GPU frees await fences.

## Acceptance evidence

CORE-001 tests deletion/reuse, invalid and foreign handles, overflow policy and move/destruction. MEM-001 proves no in-flight reuse.

## Change policy

A change requires a superseding ADR, impact on module contracts and backlog dependencies, and recorded validation. Documentation status is not implementation completion.

[Decision register](../architecture/ARC-003-decisions.md) · [Backlog](../../TASKS.md)

## CORE-001 implementation

HandlePool uses typed handles with domain identity; overflow retires a slot. Pools own unique objects and transfer identity on move. The API is externally synchronized and borrowed pointers expire at deletion/destruction. See [core guide](../../libs/core/README.md) and [validation](../core-validation.md).
