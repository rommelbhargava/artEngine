# ADR-008 — Third-party dependency policy

Status: Accepted baseline from conversation. Date: 2026-10-13. Owner: architecture role (unassigned). Scope: initial artEngine baseline.

## Context

Uncontrolled upstream changes undermine reproducibility and leak vendor choices across modules.

## Decision

Pin every external dependency to an immutable revision or exact release plus integrity verification; record source, license, owner, purpose, update process and supported configurations. Keep dependencies private to adapters wherever replaceability is useful.

## Alternatives

Floating branches/latest downloads are rejected. Vendoring or a pinned package manager is allowed only with documented provenance; wrapping every standard utility is unnecessary.

## Consequences and constraints

Maintain a dependency manifest and notices before redistribution. Build options must omit disabled subsystem dependencies. Upgrades require targeted tests and compatibility review. Never invent QHWI/importer/provider URLs, versions or capabilities.

## Acceptance evidence

DEP-001 adds the manifest, immutable resolution policy, license review and an offline/cache reproduction procedure; CI rejects unpinned additions.

## Change policy

A change requires a superseding ADR, impact on module contracts and backlog dependencies, and recorded validation. Documentation status is not implementation completion.

[Decision register](../architecture/ARC-003-decisions.md) · [Backlog](../../TASKS.md)

## DEP-001 implementation

The dependency manifest, offline-by-default archive loader, license/notice policy and pinned checkout action are implemented. Configure and CI reject missing source pins and common acquisition bypasses. See [policy](../../dependencies/README.md) and [validation](../dependency-validation.md). No C++ source library has been adopted yet.
