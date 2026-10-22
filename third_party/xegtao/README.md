# XeGTAO upstream source

Upstream: https://github.com/GameTechDev/XeGTAO
Revision: `a5b1686c7ea37788eeb3576b5be47f7c03db532c`
License: MIT; original headers and license are retained unchanged.

The snapshot version in dependencies/manifest.json is a Git pin, not a release.
Its per-file SHA256 values are verified at configure time. Git preserves the
original file bytes. The large upstream media/application tree is not needed.

artEngine wrappers call the original depth prefilter, main horizon pass, normal
calculation and denoiser. Integration code lives under integrations/qhwi. Shader
entry points, resource binding, precision macros, depth encoding, camera constants
and temporal accumulation are engine glue; edits to the upstream kernel must be
reviewed separately and recorded here.
