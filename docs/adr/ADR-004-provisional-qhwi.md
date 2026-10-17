# ADR-004 — QHWI as provisional RHI

> Reinstated 2026-10-16 as the QHWI-only production-backend direction. The offline integration wrapper and hardware gate remain required before QHWI is considered adopted.

Status: Provisional; validation required. Date: 2026-10-13. Owner: architecture role (unassigned). Scope: initial artEngine baseline.

## Context

The conversation proposed QHWI, but availability, maintenance, licenses and required capabilities have not been validated.

## Decision

Evaluate QHWI as the initial RHI implementation through integrations/qhwi. Public rhi APIs expose engine-owned descriptions/handles and capability queries, never QHWI types. Commit permanent adoption only after QHWI-002.

## Alternatives

An in-house backend or another abstraction remains a fallback. Evaluate alternatives if the gate fails rather than contaminating public APIs to fit an unverified dependency.

## Consequences and constraints

QHWI-001 must identify the authoritative source, revision, license, supported APIs and toolchains. Gate evidence covers buffer/texture creation, upload/readback, command submission, synchronization, shaders, resize/presentation and clean teardown. Placed resources/aliasing and additional queues are explicitly measured optional capabilities.

## Acceptance evidence

QHWI-002 publishes capability results and pass/fail rationale. Failure blocks GPU milestones until a superseding ADR chooses an alternative; generic task milestones proceed.

QHWI-001 records the provisional candidate source, revision/license, platform/toolchain matrix and dependency-policy conflict in [its assessment](../qhwi-assessment.md). This does not change the provisional status or adopt the dependency.

## Change policy

A change requires a superseding ADR, impact on module contracts and backlog dependencies, and recorded validation. Documentation status is not implementation completion.

[Decision register](../architecture/ARC-003-decisions.md) · [Backlog](../../TASKS.md)
