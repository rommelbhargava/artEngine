# ADR-006 — Error handling strategy

Status: Accepted baseline from conversation. Date: 2026-10-13. Owner: architecture role (unassigned). Scope: initial artEngine baseline.

## Context

Expected failures must reach tests, command clients and task dependents as structured results.

## Decision

Return a custom nodiscard Result<T> or Result<void> for recoverable boundary failures. Error carries stable category/code, message and contextual identifiers. Use assertions for programmer invariants, not input/device/import failure.

## Alternatives

Silent invalid handles lose cause; exceptions as the public protocol complicate async boundaries. Exceptions used internally by dependencies are caught and translated at adapters.

## Consequences and constraints

Categories include InvalidArgument, Unsupported, OutOfMemory, NotFound, DeviceLost, ImportFailed, DependencyFailed, Cancelled and PermissionDenied. Destructors and cleanup must not throw. Document allocation-failure limits and fatal termination cases instead of promising universal recovery.

## Acceptance evidence

CORE-001 proves value/void propagation; task and adapter tests translate failures; command outputs preserve category and command ID.

## Change policy

A change requires a superseding ADR, impact on module contracts and backlog dependencies, and recorded validation. Documentation status is not implementation completion.

[Decision register](../architecture/ARC-003-decisions.md) · [Backlog](../../TASKS.md)

## CORE-001 implementation

Result supports value/void completion, move-only non-throwing-move values and owned Error codes/messages/context. Access to the inactive alternative is a programmer error. Building error strings may allocate; complete exhaustion cannot be promised recoverable. Pool allocation failures translate bad_alloc, while non-allocation exceptions from user constructors propagate. See [validation](../core-validation.md).
