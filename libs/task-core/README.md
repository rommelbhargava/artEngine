# task-core

Status: TG-001 implemented. Layer: 1. Target: `art_task_core` (`art::task_core`).

Owns generic task descriptions, graph-scoped identities, dependency validation and deterministic topological ordering. Its only linked dependency is core; diagnostics remains an allowed dependency. Public API: `include/art/task-core/TaskGraph.hpp`.

## Contract

- `TaskGraph` is an append-only, noncopyable/nonmovable builder. `AddTask(name)` returns a typed `TaskId`; names may be empty or repeated because identity is independent of display text.
- IDs use the core process-local domain allocator, insertion index and generation 1. IDs from other builders, default IDs and forged indices/generations reject with `NotFound` and endpoint/domain context. Tasks cannot be removed or recycled in this version.
- `AddDependency(prerequisite, dependent)` adds a prerequisite edge. Duplicate edges are successful no-ops. Cycles, including self-edges, are allowed in the builder and rejected by `Compile()`.
- `Compile()` accepts an empty graph and returns an owning snapshot with read-only node/edge/order views. Builder edits and destruction cannot change existing snapshots. Views borrow the snapshot and are invalidated by its destruction or replacement.
- Ordering uses Kahn's algorithm with the smallest insertion index selected among ready nodes. It is deterministic regardless of edge insertion order. Compilation costs O(E + V log V) time and O(V + E) space; duplicate detection when adding an edge is O(E).
- Cycles return `DependencyFailed` with `blocked_task` identities for the residual graph. These include downstream blocked tasks, not only cycle members. No partial schedule is returned.
- Nodes describe the initial `Created` state. `TaskState` names the planned lifecycle states; transitions, callbacks, execution state, cancellation and cleanup belong to TG-002/TG-003 executors.
- Externally synchronize builder access. A fixed compiled snapshot can be read concurrently; its lifetime and replacement require caller synchronization. There are no worker threads or asynchronous operations here.
- Validation failures use `Result`. Standard container/string allocation failures may throw `std::bad_alloc`; failed additions leave the builder unchanged. This follows the core allocation caveat and does not promise recovery from complete memory exhaustion.

## Example

```cpp
art::task::TaskGraph graph;
auto prepare = graph.AddTask("prepare");
auto consume = graph.AddTask("consume");
if (!prepare || !consume) return 1;
if (!graph.AddDependency(prepare.Value(), consume.Value())) return 1;
auto compiled = graph.Compile();
if (!compiled) return 1;
// compiled.Value().Order() contains prepare, then consume.
```

See [graph validation](../../docs/task-graph-validation.md), [architecture](../../docs/architecture/ARC-002-module-boundaries.md) and [backlog](../../TASKS.md). Graphics resources, scene data and executor policies remain outside this module.
