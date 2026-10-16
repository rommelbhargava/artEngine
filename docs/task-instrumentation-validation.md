# TG-004 — task instrumentation validation

Verified 2026-10-14, Windows x64, MSVC 19.37, CMake 3.31.2.

Optional diagnostics correlate run identity, complete task identity, lifecycle transitions, failure phase, error data and cleanup outcomes for sequential and parallel execution. Three trace cases cover repeated runs and error correlation in both executors, filtering/throwing sinks, and cancellation identity/phase.

Task-only Debug configure/build and all 42 headless tests passed, including the in-development benchmark smoke case and independent parallel consumer. Instrumentation is delivered first; benchmark implementation, Release measurements and ticket completion follow separately.

TG-004 is now complete; see [Release benchmark evidence](task-benchmark-validation.md).
