"""Real-device foliage-mask isolation and volume-only filtering checks."""
from pathlib import Path
import sys


def main(root):
    def read(name):
        with (root / (name + '.ppm')).open('rb') as image:
            assert image.readline().strip() == b'P6'
            w, h = map(int, image.readline().split())
            assert image.readline().strip() == b'255'
            data = image.read()
            assert len(data) == w * h * 3
            return w, h, data
    w, h, sharp = read('leaf-sharp')
    soft = read('leaf-soft')[2]
    assert sharp == read('leaf-color')[2], 'Material RGB leaked into fog scattering'
    assert read('leaf-trans-sharp')[2] == read('leaf-trans-soft')[2], 'Filtering changed fog extinction'
    assert read('surface-sharp')[2] == read('surface-soft')[2], 'Filtering changed surface rendering'
    assert sharp != soft, 'Volumetric softness has no effect'
    unshadowed = read('leaf-unshadowed')[2]
    assert any(b - a > 5 for a, b in zip(soft, unshadowed)), 'Soft filtering removed all occlusion'
    def variation(data):
        total = 0
        for y in range(h // 4, h * 3 // 4):
            for x in range(w // 4, w * 3 // 4):
                i = (y * w + x) * 3
                total += abs(data[i] - data[i + 3]) + abs(data[i] - data[i + w * 3])
        return total
    a, b = variation(sharp), variation(soft)
    default = variation(read('leaf-default')[2])
    assert b < a, 'Filtering did not reduce foliage detail variation'
    assert default < a, 'Default filtering did not reduce foliage detail variation'
    print('Foliage fog checks passed: RGB-independent scattering, unchanged extinction/surfaces, '
          'retained occlusion; variation sharp/default/soft:', a, default, b)


if __name__ == '__main__':
    main(Path(sys.argv[1]))
