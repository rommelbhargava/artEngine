from pathlib import Path
from PIL import Image
import sys
root=Path(sys.argv[1])
def read(n):return list(Image.open(root/f'thin-{n}.ppm').getdata())
off,on,clear=[read(n) for n in ('off','on','unshadowed')]
lit=sum(b[1]>a[1]+10 for a,b in zip(off,on))
shadow=sum(b[1]>a[1]+10 for a,b in zip(on,clear))
assert lit>1000, ('Backlighting missing',lit)
assert shadow>100, ('Opaque occluder failed to shadow transmitted sunlight',shadow)
print('Thin lighting: brightened pixels=',lit,'; opaque shadow pixels=',shadow)

a=list(Image.open(root/'thin-leaves-0.ppm').getdata());b=list(Image.open(root/'thin-leaves-1.ppm').getdata())
leaf_lit=sum(y[1]>x[1]+10 for x,y in zip(a,b))
assert leaf_lit>500, ('Alpha-masked leaf backlighting missing',leaf_lit)
background=(6,8,10)
assert all(y==background for x,y in zip(a,b) if x==background), 'Backlighting filled alpha-mask holes'
print('Alpha-masked leaf brightened pixels=',leaf_lit,'; alpha holes preserved')
