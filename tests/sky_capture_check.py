"""Image invariants for the real-device sky suite; Python standard library only."""
from pathlib import Path
import sys


def main(root):
    def image(name):
        with (root / ('sky-' + name + '.ppm')).open('rb') as f:
            assert f.readline().strip() == b'P6'
            w, h = map(int, f.readline().split())
            assert f.readline().strip() == b'255'
            pixels = f.read()
            assert len(pixels) == w * h * 3
            return w, h, pixels
    width, height, clear = image('clear')
    pixels = {}
    for name in ('off', 'clouds', 'repeat', 'coverage-zero', 'density-zero', 'no-self-shadow',
                 'wind', 'translated', 'sun', 'zero-scattering', 'geometry-off', 'geometry-on', 'fog',
                 'proxy-hidden', 'proxy-kept', 'proxy-off', 'inside-cloud', 'high-quality'):
        w, h, data = image(name)
        assert (w, h) == (width, height), name
        pixels[name] = data
    assert pixels['off'] != clear, 'Sky does not replace empty background'
    assert sum(clear[2::3]) > sum(clear[0::3]), 'Clear atmosphere is not blue in the fixture view'
    assert pixels['clouds'] != clear, 'No cloud contribution'
    assert pixels['repeat'] == pixels['clouds'], 'Fixed-time clouds are not deterministic'
    assert pixels['coverage-zero'] == clear, 'Zero coverage is not neutral'
    assert pixels['density-zero'] == clear, 'Zero density is not neutral'
    assert pixels['wind'] != pixels['clouds'], 'Wind does not move cloud density'
    # Moving the camera -900 m is equivalent to moving density +900 m with wind.
    motion_error = max(abs(a - b) for a, b in zip(pixels['wind'], pixels['translated']))
    assert motion_error <= 3, 'Cloud field is not locked to world position: ' + str(motion_error)
    shadow_delta = [b - a for a, b in zip(pixels['clouds'], pixels['no-self-shadow'])]
    assert min(shadow_delta) >= -1 and max(shadow_delta) > 2, 'Cloud self-shadowing has no valid contribution'
    assert pixels['sun'] != clear, 'Sky does not follow the sun'
    assert max(pixels['zero-scattering']) == 0, 'Zero atmosphere coefficients still add sky scattering'
    for y in range(height // 2, height * 3 // 4):
        start = (y * width + width // 4) * 3
        end = (y * width + width * 3 // 4) * 3
        assert pixels['geometry-off'][start:end] == pixels['geometry-on'][start:end], 'Sky overpainted foreground geometry'
    assert pixels['fog'] != pixels['geometry-on'], 'Fog no longer composes over scene and sky'
    assert pixels['proxy-kept'] == pixels['geometry-on'], 'Opt-out changed imported sky geometry'
    assert pixels['proxy-off'] == pixels['geometry-off'], 'Disabling sky did not restore imported sky'
    assert pixels['proxy-hidden'] != pixels['proxy-kept'], 'Imported sky proxy was not replaced'
    assert max(pixels['inside-cloud']) > 0, 'Inside-cloud rendering produced no light'
    assert pixels['high-quality'] != clear, 'High-quality cloud marching is missing'
    print('Sky images passed: scattering, clouds, neutral controls, sun, self shadows, '
          'foreground clipping, fog, deterministic time and world-space wind; motion error:', motion_error)


if __name__ == '__main__':
    main(Path(sys.argv[1]))
