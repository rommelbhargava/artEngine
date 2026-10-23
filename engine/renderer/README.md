# renderer

Status: REN-001/002/003 and NEURAL-003 integration slices complete; GPU scene rendering remains
backend-specific to QHWI and optional feature paths are opt-in.

`NeuralIntegration.hpp` adds a measured optional neural feature boundary. It exposes a stable
logical output, records inference and end-to-end latency, falls back to the CPU provider when a
hardware provider is unavailable, and declares explicit render-graph input/output accesses. The
disabled path compiles directly to the baseline PBR pass. `art_neural_renderer_check` covers both
paths and the provider fallback.
