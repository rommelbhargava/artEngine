# world-streaming

Status: STREAM-001 and STREAM-002 complete; the next M8 work is the remaining neural renderer
integration.

The module owns deterministic cell prioritization, budgets, cancellation, catalog-backed request
lifecycle, large-coordinate camera rebasing, and a backend-neutral residency ledger. `ResidencyLedger`
requires a real QHWI/RHI fence for eviction and keeps pending bytes until the matching queue timeline
completes, while GPU payload allocation remains owned by `gpu-memory`.

`art_world_streaming_check` covers policy, request states, camera-relative coordinates, and fence
collection/metrics.
