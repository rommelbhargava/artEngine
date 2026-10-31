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
    if (root / 'fog-rays-clear.ppm').exists():
        check_rays(root)


def check_rays(root):
    width, height, clear = read_ppm(root, 'rays-clear')
    captures = {}
    for name in ('shadowed', 'unshadowed', 'reference', 'low', 'absorbing'):
        w, h, pixels = read_ppm(root, 'rays-' + name)
        assert (w, h) == (width, height)
        captures[name] = pixels
    shadowed, unshadowed = captures['shadowed'], captures['unshadowed']
    deltas = [b - a for a, b in zip(shadowed, unshadowed)]
    assert min(deltas) >= -1, 'Shadowing must not add energy'
    assert max(deltas) > 10 and sum(d > 2 for d in deltas) > 300, 'No volumetric shadow contribution'
    assert all(a <= b + 1 for a, b in zip(captures['absorbing'], clear)), 'Zero scattering adds light'
    error = lambda pixels: sum(abs(a - b) for a, b in zip(pixels, captures['reference'])) / len(clear)
    medium_error, low_error = error(shadowed), error(captures['low'])
    assert medium_error <= low_error * 1.05 + .05, '64-step result does not approach 128-step reference'
    # Independent homogeneous single-scattering reference with shadows disabled.
    x = ((width // 2 + .5) / width * 2 - 1) * .75 * width / height
    y = -((height // 2 + .5) / height * 2 - 1) * .75
    length = math.sqrt(1 + x * x + y * y)
    az, el = math.radians(35), math.radians(55)
    cosine = (x * math.sin(az) * math.cos(el) + y * math.sin(el)
              - math.cos(az) * math.cos(el)) / length
    g = .1
    phase = (1 - g * g) / (4 * math.pi * (1 + g * g - 2 * g * cosine) ** 1.5)
    illumination = .015 + 3 * 6 * phase
    t = math.exp(-2 * .65 * length)
    center = ((height // 2) * width + width // 2) * 3
    for channel, color in enumerate((.9, .85, .7)):
        expected = min(255, clear[center + channel] * t + color * 255 * illumination * (1 - t))
        assert abs(unshadowed[center + channel] - expected) <= 2, 'Single-scattering / phase reference mismatch'
    print('God rays passed: real shadow attenuation, zero-source absorption, phase reference, '
          '64/128 mean error', round(medium_error, 4), 'vs 16/128', round(low_error, 4))


if __name__ == '__main__':
    main(pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else 'out/captures'))
