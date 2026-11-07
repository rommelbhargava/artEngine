"""Camera/scene/sun covariance check using rendered GPU fog captures."""
import sys
from pathlib import Path
from PIL import Image, ImageChops, ImageStat
root=Path(sys.argv[1])
for prefix in ('', 'soft-'):
    reference=Image.open(root/f'{prefix}rotation-0.ppm').convert('RGB')
    for angle in (90,180,270):
        image=Image.open(root/f'{prefix}rotation-{angle}.ppm').convert('RGB')
        assert image.size==reference.size
        error=ImageStat.Stat(ImageChops.difference(reference,image)).mean
        print(prefix, angle, 'rotation RGB mean absolute error:', error)
        assert max(error)<.1, 'Scene/camera/sun rotation changed fog illumination'
