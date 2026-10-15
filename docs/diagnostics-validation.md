# CORE-002 validation

Date: 2026-10-14. Toolchain: CMake 3.31.2, MSVC 19.37, Visual Studio 2022 x64, Windows SDK 10.0.22621.0.

| Configuration | Build | CTest |
|---|---|---|
| Task-only Debug | Pass | 3/3 |
| Full Debug | Pass | 4/4 |
| Full Release | Pass | 4/4 |

## Behavioral evidence

- A recording sink retains owned category/message/severity/correlation and counter context.
- Filtered/no-sink/off lazy emission never invokes the builder; disabled overhead is bounded by fixed state checks, not a measured speed claim.
- Eight workers deliver 8,000 distinct correlation IDs without loss/duplication.
- Registration changes concurrently with 1,000 emissions; a stable sink receives every event.
- Latches hold an in-flight callback while its token resets. Reset completes, subsequent emission is filtered, and the sink stays alive until the callback returns.
- Move/assignment/expired-context tokens unregister safely; a sink can unregister itself from its callback.
- Recursive delivery is suppressed; a throwing sink increments failed count while a healthy sink still receives the event.
- Spans preserve correlation and monotonic begin/end ordering with nonnegative duration.
- VERIFY evaluates once; false VERIFY returns false in Release. Tests themselves do not depend on assert.
- Diagnostics and Assert headers compile as independent translation units.

No race-detector, other compiler/OS, exhaustive allocation fault-injection, shutdown-while-using-the-same-object, GPU tracing or absolute overhead measurements are claimed. Pool/core and build smoke tests remain green. CMake's platform thread support is the only added platform dependency; no third-party download occurs.
