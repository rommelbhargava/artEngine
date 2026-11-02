from pathlib import Path
from PIL import Image,ImageStat
import sys
root=Path(sys.argv[1]);means={}
for name in ['zero','quarter','full','red','blue','absorbed']:
 means[name]=ImageStat.Stat(Image.open(root/f'material-{name}.ppm').crop((160,120,480,360))).mean
energy=lambda name:sum(means[name])/3
assert energy('full')>energy('quarter')+10,means
assert means['red'][0]>means['red'][2]+20,means
assert means['blue'][2]>means['blue'][0]+20,means
assert energy('absorbed')<energy('full')*.8,means
print('Authored factor/color/thickness GPU checks passed:',means)
