from pathlib import Path
from PIL import Image
import sys
root=Path(sys.argv[1])
for name in ('blue','leaf'):
    off=list(Image.open(root/f'translucency-{name}-off.ppm').getdata())
    on=list(Image.open(root/f'translucency-fast-{name}.ppm').getdata())
    bright=sum(sum(b)-sum(a)>15 for a,b in zip(off,on))
    assert bright>500,(name,bright)
    print(name,'transmission-brightened pixels:',bright)
