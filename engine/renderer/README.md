# renderer lighting extensions

LIGHT-006 Dynamic diffuse GI is complete as a bounded DDGI evaluation slice. `DynamicDiffuseGi.hpp`
selects DDGI only when compute and ray-query capabilities are available, otherwise retaining the
HDR IBL fallback. Probe volume size, rays per probe, updates per frame, irradiance memory and full
update cadence are validated before graph construction. The evaluation result reports probes and
rays updated, bounce energy, leakage risk and update latency for moving-light/occluder fixtures.

The current implementation is a measured contract and graph integration point; persistent probe
cache, scene-specific ray tracing hardware, and denoising remain future expansions.
