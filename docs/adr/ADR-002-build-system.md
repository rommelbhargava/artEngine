# ADR-002 — Build system

Status: Accepted baseline from conversation. Date: 2026-10-13. Owner: architecture role (unassigned). Scope: initial artEngine baseline.

## Context

Separate buildable modules and inspectable dependency edges are foundational requirements.

## Decision

Use target-oriented CMake with explicit art_* targets, PUBLIC/PRIVATE dependency visibility, out-of-source builds and CTest integration. Use presets for repeatable developer/CI configurations once the minimum CMake version is chosen.

## Alternatives

A single global target defeats modularity. Meson/Bazel are alternatives but no migration benefit has been demonstrated for this baseline.

## Consequences and constraints

Do not use global include paths or linker flags. Provide a task-only build option with no graphics dependency download. Pin external dependencies independently of CMake itself.

## Acceptance evidence

ARC-004 records a CMake minimum, configures task-only and full configurations, and CI checks forbidden target closures.

## Change policy

A change requires a superseding ADR, impact on module contracts and backlog dependencies, and recorded validation. Documentation status is not implementation completion.

[Decision register](../architecture/ARC-003-decisions.md) · [Backlog](../../TASKS.md)
