# core

Status: CORE-001 implemented. Target: art_core (compiled static library), alias art::core. Dependencies: C++20 standard library only.

## Public API

- Error.hpp: fixed numeric ErrorCode categories, owned message and key/value context.
- Result.hpp: nodiscard Result<T> and Result<void>, named Success/Failure factories, explicit success inspection and value/error access.
- Handle.hpp: typed domain/index/generation identity.
- HandlePool.hpp: one owning pool, validated borrowing, deletion, reuse and overflow retirement.
- BuildInfo.hpp: baseline version/C++ metadata.

Result values must have non-throwing move construction; move-only types are supported. Calling Value on failure or GetError on success is a programmer error. Inspect the result before accessing either alternative. Allocation of diagnostic strings/context can itself fail; this API does not promise recovery from complete memory exhaustion.

HandlePool is externally synchronized, noncopyable and movable. Handles are non-owning, process-local identities, never persistent asset IDs. A pool move transfers domain identity and objects; moved-from pools are reusable with a fresh identity. Move assignment destroys prior destination objects and invalidates their handles. Object pointers survive slot-vector growth and pool moves, but expire on deletion, replacement or pool destruction. No asynchronous lifetime lease is implied.

Default generations are uint32_t. At maximum generation an erased slot is permanently retired. A narrower unsigned generation type may be chosen for testing or small pools; Handle<T> still carries uint32_t generation. Domain IDs never recycle within the linked art_core allocator instance; exhausted domains fail allocation. Cross-process or independently linked plugin/runtime handle interchange is unsupported.

Emplace catches std::bad_alloc from allocation/object construction without consuming a reusable slot. Other constructor exceptions propagate; supplied types must be nothrow destructible. Get/Erase return NotFound for invalid, stale or foreign handles. Size/Contains inspect state without allocating. Handles are identities, not an access-control boundary against deliberate fabrication.

## Validation

Framework-free behavioral checks remain active in Debug and Release. CTest covers value/void error propagation, move-only values, invalid/foreign/stale handles, stable borrowed addresses, pool moves/reassignment, ownership cleanup, allocation failure/retry and generation retirement. Every public header also compiles independently. Catch2 setup remains TEST-001 work.

[CORE-001 validation](../../docs/core-validation.md) · [Backlog](../../TASKS.md) · [Ownership ADR](../../docs/adr/ADR-005-handles-ownership.md) · [Error ADR](../../docs/adr/ADR-006-error-handling.md)
