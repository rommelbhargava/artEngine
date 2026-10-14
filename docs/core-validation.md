# CORE-001 validation

Validated on 2026-10-13 with MSVC 19.37, CMake 3.31.2, Visual Studio 2022 x64.

| Configuration | Build | CTest |
|---|---|---|
| Task-only Debug | Pass | 2/2 |
| Full Debug | Pass | 3/3 |
| Full Release | Pass | 3/3 |

Behavioral coverage: successful values and void completion; structured failure propagation preserving command/asset context; move-only values; Result<Error> disambiguation; invalid/foreign/out-of-range/stale handles; repeated deletion; reuse; stable borrowed addresses through 1024 allocations; move construction/assignment and moved-from reuse; prior destination invalidation; owner destruction; reduced-width generation exhaustion/slot retirement; allocation failure for new and reused slots with successful retry.

Header checks compile BuildInfo, Error, Result, Handle and HandlePool in separate translation units without prerequisite includes. The core target has no rendering/executor/vendor dependency. These checks use a minimal non-asserting harness until TEST-001 selects the test framework.

No claim of exhaustive allocator fault injection, uint64 domain exhaustion testing, plugin interoperability, GPU retirement or thread-safe pool mutation is made. External synchronization and asynchronous lifetime leases remain the caller's responsibility.
