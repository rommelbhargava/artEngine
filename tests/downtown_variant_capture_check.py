from pathlib import Path
from PIL import Image,ImageStat
import sys
root=Path(sys.argv[1])
for color in ['blue','grey','yellow']:
 off=ImageStat.Stat(Image.open(root/f'variant-{color}-0.ppm').crop((80,30,570,300))).mean
 on=ImageStat.Stat(Image.open(root/f'variant-{color}-1.ppm').crop((80,30,570,300))).mean
 gain=(sum(on)-sum(off))/3
 assert gain>.1,(color,off,on)
 print(color,'backlighting ROI gain:',gain)
