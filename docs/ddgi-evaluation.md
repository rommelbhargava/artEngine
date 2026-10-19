# LIGHT-006 — dynamic diffuse GI evaluation

The current renderer keeps IBL as the supported diffuse fallback. DDGI is gated
on compute and ray-query support; QHWI's current adapter does not expose that
capability, so it must select the fallback rather than silently emulate rays.

`DynamicDiffuseGi.hpp` defines a backend-neutral probe volume. Its evaluation
reports probe count, irradiance storage, rays per frame and frames per complete
update. The initial volume of 8×4×8 probes, 128 rays and 32 updates per frame
uses 256 probes, 4,096 rays per frame and refreshes in eight frames.

The graph declaration writes one `ddgi-irradiance` logical output before PBR
consumes it. STREAM-001 must provide streamed volume residency and moving-light/
occluder fixtures before this becomes an executable renderer feature.
