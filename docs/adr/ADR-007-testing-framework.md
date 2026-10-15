# ADR-007 — Testing framework

Status: Accepted and implemented by TEST-001 (2026-10-14). Date: 2026-10-13. Owner: architecture role (unassigned). Scope: initial artEngine baseline.

## Context

The conversation agreed automated unit/integration tests but did not select a named framework. This ADR makes that remaining choice explicit.

## Decision

Use Catch2 3.16.0 for first-party C++ unit/integration tests, exposed through CTest automatic discovery. The official release commit/archive SHA256 and retained BSL-1.0 license are recorded in the dependency manifest. Keep runtime libraries independent of the test framework.

## Alternatives

GoogleTest and doctest are valid alternatives; change this record before implementation if the toolchain review favors one. Custom assertion-only harnesses would duplicate discovery/reporting.

## Consequences and constraints

Unit tests run headlessly without graphics. Label GPU tests separately; a missing device produces an explicit skip, never gate evidence. Architecture checks and image/reference tests supplement behavioral unit tests.

## Acceptance evidence

TEST-001 selects exact release/license, runs CTest on chosen toolchains, demonstrates failure reporting and separates headless versus GPU jobs.

## Change policy

A change requires a superseding ADR, impact on module contracts and backlog dependencies, and recorded validation. Documentation status is not implementation completion.

[Decision register](../architecture/ARC-003-decisions.md) · [Backlog](../../TASKS.md)

## TEST-001 implementation

Core and diagnostics cases are migrated to Catch2 with named CTest discovery. An intentional-failure subprocess verifies nonzero exit and JUnit assertion reporting. Headless presets/CI filter the headless label; a separate GPU test preset fails on an empty selection until real GPU cases exist. No graphics validation is claimed. Testing-disabled builds require no Catch2 cache. See [test guide](../../tests/README.md).
