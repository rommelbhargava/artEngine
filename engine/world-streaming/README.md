# world-streaming

Status: STREAM-001 world-cell policy and request lifecycle complete; STREAM-002 large-coordinate
fence-aware residency remains next.

`ResidencyPlanner.hpp` owns deterministic cell prioritization, load/evict budgets, cancellation,
missing and unavailable reporting, camera rebasing, and a backend-neutral `StreamingSession`.
The session issues catalog-backed load tokens and tracks requested, loading, resident, failed and
cancelled states. Asset payloads and GPU memory remain owned by their respective systems; this
module only owns policy and request state.

`art_world_streaming_check` covers the planner and lifecycle transitions.
