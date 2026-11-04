# RT surface matching for thin-material lighting

The depth prepass and the RT camera query used to select surfaces independently. A single-sided backface can be invisible to the rasterizer while the RT query still selects it; alpha-tested or overlapping leaves can likewise cause the query to find a different material than the displayed surface. The PBR shader then used the other surface's transmitted sunlight and reflections.

The RT query now selects the alpha-tested candidate closest to the pixel's rasterized linear depth, within a bounded window. When no sufficiently close candidate exists (for example due to raster mesh LOD), sun visibility is evaluated at the raster position and the material keeps the environment-reflection fallback. The negative packed visibility value marks that fallback; it is decoded before shadow and transmission use. The encoding stays in the exactly representable range of the existing RGBA16F channel.

`scripts/Test-PrimaryVisibility.ps1` compares an illuminated thin leaf with and without a raster-invisible opaque backface. Before the fix mean RGB image difference was 12.91, 16.49, 9.13 (8-bit levels); after it the images match exactly. The fixture requires active hardware RT and checks GPU validation. `scripts/Test-ThinLighting.ps1` covers leaf-mask holes and opaque blocker shadows, and `scripts/Test-RayTracing.ps1` covers the existing reflection, shadow, fog, resize and edit paths.

Full Downtown captures with explicit material profile: `out/captures/translucency-fixed-blue.ppm` and `translucency-fixed-leaf.ppm`; `scripts/Test-DowntownPerformance.ps1 -Label translucency-rotation -Frames 180` performs a full rotation. Material authoring is described in [authored-thin-materials.md](authored-thin-materials.md).
