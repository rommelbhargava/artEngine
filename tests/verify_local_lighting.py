"""Compare P6 GPU fixture captures using only Python's standard library."""
import sys
from pathlib import Path
root = Path(sys.argv[1] if len(sys.argv) > 1 else 'out/captures')
def read(mode):
    magic, size, maximum, data = (root / ('light-' + mode + '.ppm')).read_bytes().split(b'\n', 3)
    assert magic == b'P6' and size == b'1920 1080' and maximum == b'255'
    assert len(data) == 1920 * 1080 * 3
    return data
def scene(data):
    return b''.join(data[(y*1920+820)*3:(y+1)*1920*3] for y in range(1080))
def center(data):
    i = (540*1920+960)*3
    return tuple(data[i:i+3])
off = read('off')
for mode in ('outside-range', 'outside-cone', 'disabled'):
    assert scene(read(mode)) == scene(off), mode + ' must match no-local-light output'
point, spot = center(read('point')), center(read('spot'))
base = center(off)
assert point[0] > base[0]+5 and point[1:] == base[1:], ('point', base, point)
assert spot[2] > base[2]+5 and spot[:2] == base[:2], ('spot', base, spot)
print('GPU lighting checks passed: point', point, 'spot', spot, 'baseline', base,
      '; range/cone/disabled scenes match exactly outside the overlay')
