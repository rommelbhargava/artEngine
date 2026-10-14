# ADR-001 — C++ language version

Status: Accepted baseline from conversation. Date: 2026-10-13. Owner: architecture role (unassigned). Scope: initial artEngine baseline.

## Context

Modern language features are useful, but compiler portability and a consistent baseline matter more than adopting the newest standard.

## Decision

Use C++20 for all first-party library interfaces and implementations. Use standard facilities before adding utility dependencies. Do not use C++23 std::expected; the shared Result type is defined in core.

## Alternatives

C++17 would require more custom facilities; C++23 would increase toolchain requirements. Neither is the initial baseline.

## Consequences and constraints

Select and record supported compiler versions in ARC-004; compile public headers independently on the selected toolchains. Avoid ABI claims between incompatible compilers.

## Acceptance evidence

Configure every target with cxx_std_20; prohibit accidental later-standard APIs; CI builds the selected compiler matrix.

## Change policy

A change requires a superseding ADR, impact on module contracts and backlog dependencies, and recorded validation. Documentation status is not implementation completion.

[Decision register](../architecture/ARC-003-decisions.md) · [Backlog](../../TASKS.md)
