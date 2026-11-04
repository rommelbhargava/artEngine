from pathlib import Path
from PIL import Image,ImageChops,ImageStat
import sys
root=Path(sys.argv[1]);a=Image.open(root/'primary-fixed-reference.ppm');b=Image.open(root/'primary-fixed-backface.ppm')
assert ImageStat.Stat(a).mean[1]>50,'Reference leaf is not visibly illuminated'
error=ImageStat.Stat(ImageChops.difference(a,b)).mean
assert max(error)<.05,('Invisible backface changed visible leaf lighting',error)
print('Depth-matched RT surface: invisible-backface image MAE=',error)
