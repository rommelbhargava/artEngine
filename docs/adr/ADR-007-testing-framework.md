# ADR-007 — Testing framework

Status: Proposed: Catch2; acceptance pending. Date: 2026-10-13. Owner: architecture role (unassigned). Scope: initial artEngine baseline.

## Context

The conversation agreed automated unit/integration tests but did not select a named framework. This ADR makes that remaining choice explicit.

## Decision

Propose Catch2 for first-party C++ unit/integration tests, exposed through CTest. Use a pinned release selected after license/toolchain review. Keep runtime libraries independent of the test framework.

## Alternatives

GoogleTest and doctest are valid alternatives; change this record before implementation if the toolchain review favors one. Custom assertion-only harnesses would duplicate discovery/reporting.

## Consequences and constraints

Unit tests run headlessly without graphics. Label GPU tests separately; a missing device produces an explicit skip, never gate evidence. Architecture checks and image/reference tests supplement behavioral unit tests.

## Acceptance evidence

TEST-001 selects exact release/license, runs CTest on chosen toolchains, demonstrates failure reporting and separates headless versus GPU jobs.

## Change policy

A change requires a superseding ADR, impact on module contracts and backlog dependencies, and recorded validation. Documentation status is not implementation completion.

[Decision register](../architecture/ARC-003-decisions.md) · [Backlog](../../TASKS.md)
