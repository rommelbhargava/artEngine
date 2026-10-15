# TG-001 — task graph validation

Verified 2026-10-14 on Windows x64, Visual Studio 2022 / MSVC 19.37, CMake 3.31.2.

## Results

- `cmake --preset windows-task-only` and its Debug build passed, including independent compilation of the public TaskGraph header.
- `ctest --preset windows-task-only`: 22/22 passed. Six named graph cases cover empty/reversed-chain ordering, a diamond with disconnected work and duplicate edges, missing/foreign/invalid-generation IDs, self/multi-node cycles, snapshot lifetime, and a 4,097-node chain without recursive traversal.
- The same suite includes existing core/diagnostics checks, dependency policy, failure-report verification, all 22 architecture fixtures and the standalone Debug consumer.
- The standalone source-subset consumer also built and ran in Release. It constructs and compiles a real graph while linking only task-executors (which exposes task-core), without engine sources, Catch2 or downloads.
- `cmake --preset windows-full` passed the module/header guard. The full-engine build/test suite was not rerun for this ticket.
- `git diff --check` passed.

## Scope

Task-core is now a compiled library linked only to core. Its append-only builder validates graph-scoped identities, rejects invalid edges without mutation, and compiles owning immutable descriptions with deterministic ready-node ordering. Cycle errors identify the residual blocked tasks; they do not claim every reported task belongs directly to a cycle.

Lifecycle states are descriptions only. Task callbacks, transitions, initialization/cleanup and execution policy remain TG-002/TG-003 work. M1 remains in progress. See the [API contract](../libs/task-core/README.md) for lifetime, allocation, synchronization and complexity guarantees.
