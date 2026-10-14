# viewer

Status: Planned implementation. Layer: 7. Proposed target: `art_viewer`.

## Purpose and ownership

Minimal launch/import/camera/render application for the MVP.

Viewer owns runtime/window lifetime; runtime drains work before window/device destruction.

## Dependency contract

Allowed direct dependencies: engine-runtime, engine-command; selected backend adapter at composition root.

Keep engine policy in libraries; no direct QHWI calls outside backend construction.

Dependencies listed here are permissions, not requirements to link everything. Public headers live in `include/art/viewer/`; private code lives in `src/`. Link only public API requirements as PUBLIC; keep adapter dependencies PRIVATE. All APIs must document thread affinity and asynchronous completion. Handles borrow identity; runtime failures return Result.

## Initial delivery

Backlog: APP-001. Acceptance: Import and view a glTF scene; capture frames; resize/close safely.

Implementation adds this explicit target and focused tests; no C++ or build target exists in this documentation package yet.

## References

- [Project overview](../../README.md)
- [Architecture rules](../../docs/architecture/ARC-002-module-boundaries.md)
- [Decision register](../../docs/architecture/ARC-003-decisions.md)
- [Backlog](../../TASKS.md)
