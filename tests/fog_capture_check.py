"""Check the real-device fog fixtures described in docs/fog-volumes.md.

Usage: python tests/fog_capture_check.py out/captures
Only the Python standard library is required.
"""
import math
import pathlib
import sys


def read_ppm(root, name):
    with (root / ('fog-' + name + '.ppm')).open('rb') as image:
        assert image.readline().strip() == b'P6'
        width, height = map(int, image.readline().split())
        assert image.readline().strip() == b'255'
        pixels = image.read()
        assert len(pixels) == width * height * 3
        return width, height, pixels


def main(root):
    width, height, baseline = read_ppm(root, 'off')
    images = {}
    for name in ('on', 'zero', 'behind', 'inside', 'occluded', 'triple', 'equivalent'):
        w, h, pixels = read_ppm(root, name)
        assert (w, h) == (width, height), name + ': dimensions changed'
        images[name] = pixels
    for name in ('zero', 'behind', 'occluded'):
        assert images[name] == baseline, name + ': expected identical scene'
    changed = sum(images['on'][i:i + 3] != baseline[i:i + 3]
                  for i in range(0, len(baseline), 3))
    assert 0 < changed < width * height, 'Visible box must affect a bounded screen region'
    assert images['inside'] != baseline, 'Camera-inside fog must remain visible'
    # Three coincident density-150 volumes must match one density-450 volume.
    error = max(abs(a - b) for a, b in zip(images['triple'], images['equivalent']))
    assert error <= 1, 'Overlapping extinction is inconsistent: ' + str(error)
    # Independent physical reference: the center ray crosses .02 scene units.
    center = ((height // 2) * width + width // 2) * 3
    t = math.exp(-150 * .02)
    for channel, color in enumerate((.3, .7, .9)):
        expected = baseline[center + channel] * t + color * 255 * (1 - t)
        assert abs(images['on'][center + channel] - expected) <= 2, 'Beer-Lambert mismatch'
    print('Fog captures passed: bounded region, neutral controls, opaque occlusion, '
          'inside camera, overlap and Beer-Lambert reference; changed pixels:', changed)


if __name__ == '__main__':
    main(pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else 'out/captures'))
