# diagnostics

Status: CORE-002 implemented. Layer: 0. Target: art_diagnostics (compiled static library), alias art::diagnostics. Public dependency: core. Private platform dependency: CMake Threads::Threads. No external package is fetched.

## Public interfaces

Diagnostics.hpp provides DiagnosticEvent, DiagnosticSink, Diagnostics, SinkRegistration, EmissionReport and ScopedSpan. Assert.hpp provides ART_ASSERT and ART_VERIFY.

Events own category/message/context, severity, kind, correlation ID, steady-clock timestamp and a numeric value. Kinds are Log, Counter, SpanBegin and SpanEnd. Counter values and span durations (seconds) use the value field. Clients supply correlation IDs, task/resource/command identifiers and any domain-specific metadata; this module does not interpret rendering or task semantics.

Diagnostics contexts are explicit. Copies share one registry/filter; independently constructed contexts are isolated. No global renderer/logger state is introduced. Avoid using a moved-from context until assigning it a live context.

## Sink ownership and threading

The host supplies a shared sink and retains the move-only registration token. The registry retains the sink while registered. Reset/token destruction removes it from future snapshots and does not wait for callbacks already in progress. Each in-flight snapshot retains the sink until delivery finishes. Sink code must copy event data it retains. Duplicate registrations are permitted and each receives a callback.

Emit, Register, filtering and separate-token removal support concurrent use. Calls into the same sink may overlap, so sinks must synchronize mutable state. A registration token itself must not be concurrently moved/reset. Context/token lifetime changes must not race access to that same C++ object.

The registry mutex is released before callbacks or removed-sink destruction. Callbacks can unregister/register sinks. A snapshot already obtained may still deliver to a removed sink. Registration during a callback affects future snapshots. Same-thread recursive emission, including across contexts, is suppressed to prevent cycles. Unrelated emitting threads continue normally.

Emit reports delivered/failed counts and filtering. Each throwing sink counts as failed; other sinks still receive the event. Snapshot/registration/builder bad_alloc is translated to Result failure where possible. Creating a context, copying event payloads and constructing ScopedSpan may allocate/throw; error construction can also allocate. Other user event-builder exceptions propagate. No complete-out-of-memory recovery is promised.

## Filtering and instrumentation

Default minimum level is Info; Off disables all levels. IsEnabled is a constant amount of atomic/thread-local checking. Use EmitLazy when event construction is expensive: when filtered/no sink exists, its builder is not invoked and no clock, event string, callback or registry snapshot is created. Caller argument evaluation still occurs before the API call. Under concurrent registry/filter changes, a builder may run for an event later filtered by Emit.

Log lazily creates structured log events. For custom counters, use EmitLazy with kind Counter and value. ScopedSpan produces correlated Debug begin/end events and elapsed seconds, retaining the context by value. It emits an end only if the begin reached at least one sink; runtime filtering/registration changes can still produce incomplete pairs. Destruction is best effort, discards delivery reports and never throws; no timing-accuracy/performance claim is made.

ART_ASSERT is a programmer-invariant check and may not evaluate its expression in Release. ART_VERIFY always evaluates exactly once and returns bool; a false result asserts in Debug. Runtime failures belong in Result/Error.

## Validation and scope

Headless tests cover filtering/lazy builders, structured log/counter metadata, null sinks, token moves/expiration, concurrent emit/register/remove, in-flight sink retention, self-unregistration, recursive suppression, sink exceptions, spans and assertion helpers. Both public headers compile independently. Debug and Release tests run without Catch2 until TEST-001 establishes the chosen framework.

[Validation](../../docs/diagnostics-validation.md) · [Backlog](../../TASKS.md) · [Architecture](../../docs/architecture/ARC-002-module-boundaries.md)

Example:

```cpp
art::diagnostics::Diagnostics diagnostics;
auto registration = diagnostics.Register(myThreadSafeSink);
if (!registration) { /* handle registration.GetError() */ }
else {
    auto token = std::move(registration).Value();
    auto result = diagnostics.Log(art::diagnostics::Level::Info,
                                  "assets", "Import complete", commandId);
    // Inspect result and result.Value().failed as appropriate.
} // token unregisters the sink; in-flight callbacks retain it until finished
```
