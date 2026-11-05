"""Compare reconstructed fog against the full-resolution reference."""
import sys
from pathlib import Path
from PIL import Image, ImageChops, ImageStat

root = Path(sys.argv[1])
full = Image.open(root / 'full.ppm').convert('RGB')
half = Image.open(root / 'half.ppm').convert('RGB')
assert full.size == half.size == (641, 361), (full.size, half.size)
difference = ImageChops.difference(full, half)
mean = ImageStat.Stat(difference).mean
print('Half-resolution fog RGB mean absolute error:', mean)
assert max(mean) < 5, 'Reconstructed fog diverges from reference'
