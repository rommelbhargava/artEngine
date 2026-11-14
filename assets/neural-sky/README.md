# Trained clear-sky model

This is an artEngine-trained implementation of the **6-12-3 network** in
[A Machine-Learning-Driven Sky Model](https://thomasbashfordrogers.com/Papers/MLDSM.pdf)
by Satilmis, Bashford-Rogers, Chalmers and Debattista (IEEE CG&A).
It is not an authors' pretrained model or a reproduced Hosek dataset.

`model.json` records weights, domain, seeds, optimizer, and validation results.
`tools/neural-sky/train.py` generates synthetic HDR targets from artEngine's
16-view-step / 6-light-step single-scattering atmosphere, without a solar disk.
No photographs, downloaded training data, or Downtown West assets are included.
The generated Slang arrays are compiled into the viewer; Python is offline only.

Architecture: six inputs (sqrt(turbidity), sun zenith, canonical XYZ view,
Euclidean view-to-sun distance), one 12-neuron hidden layer, three outputs.
Both layers use 1/(1+x*x). Radiance decoding follows Eq.7. Rotation uses Eq.10,
with engine Y-up converted to paper Z-up and canonical sun azimuth pi.
Unlike the paper's SGD/momentum training, this fit uses Adam followed by LBFGS,
with a small additional log-radiance loss to preserve bright circumsolar values.

Domain: above-horizon daytime sky, sun zenith 0..pi/2, haze parameter 1..6,
fixed 100 m observer altitude, Rayleigh scale 1, Mie scale turbidity/2.
Here 'turbidity' controls this synthetic reference's haze; it is not a calibrated
Preetham/Hosek turbidity measurement. The solar disk is rendered separately.

Rebuild weights: `python tools/neural-sky/train.py` (numpy and torch).
Validate: `python tests/neural_sky_check.py` (also Pillow).
Current independent test: 20,000 samples, linear HDR NRMSE 9.86%,
linear tone-mapped RMSE 1.02% at unit intensity/exposure. These are approximation
errors, not claims of exact physical accuracy. Training artifacts are deterministic
on the tested CPU/PyTorch setup; numerical differences between library versions
can change fitted weights. The shipped weights require no runtime training.
