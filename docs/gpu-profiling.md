# GPU profiling and cascade demand

The vendored QHWI D3D12 timer patch records timestamps at explicit beginTimerQuery/endTimerQuery boundaries. Previously its scheduled timer ended at the first native pass, undercounting multi-pass scene/shadow scopes. The patch supports independent nested scopes without changing the public QHWI API; it is an artEngine-local modification to the pinned source and must be retained/reviewed during upgrades.

The viewer uses two fence-protected query slots. Whole-frame timing encloses recorded GPU commands (not CPU recording or presentation). Depth, AO and fog/sky/UI have separate scopes. Existing shadow timing now includes all cascades; scene timing includes all PBR batches and composition. Logged PBR time subtracts nested composition; the displayed whole-frame GPU time comes from its own query, not an incomplete sum. Logs include averages and sample counts; the last two in-flight frames are excluded from aggregate samples. The image regression checks that non-overlapping child averages fit within the full-frame scope with small tolerance.

CPU task timings remain CPU recording costs. Do not add them to GPU times because execution can overlap. Fog and sky currently share one composition draw and are reported together.
