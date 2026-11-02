"""Compare fixed-camera full Downtown captures across the RT introduction."""
from pathlib import Path
from PIL import Image, ImageChops, ImageStat
import sys
root=Path(sys.argv[1]);roi=(80,40,850,500)
def load(name):return Image.open(root/(name+'.ppm')).crop(roi)
def error(a,b):return sum(ImageStat.Stat(ImageChops.difference(a,b)).mean)/3
old=load('umbrella-city-old');current=load('umbrella-city-current')
first=load('umbrella-first-rt');fixed=load('umbrella-fixed')
before=error(old,current);after=error(old,fixed)
assert error(first,current)<2, 'First RT revision did not reproduce current darkening'
assert before>5, 'Old/current difference not reproduced'
assert after<before*.5, 'Fix did not substantially restore old umbrella lighting'
print(f'Umbrella ROI: old/current MAE={before:.3f}, old/fixed={after:.3f}; first-RT/current={error(first,current):.3f}')
