"""Image assertions on real GPU results; no renderer-generated reference images."""
from pathlib import Path
import sys


def main(root):
    def read(name):
        with (root/(name+'.ppm')).open('rb') as stream:
            assert stream.readline().strip() == b'P6'
            w, h = map(int, stream.readline().split())
            assert stream.readline().strip() == b'255'
            data = stream.read()
            assert len(data) == w*h*3
            return w, h, data
    w, h, on = read('mirror-on')
    off = read('mirror-off')[2]
    # Lower half of the floor contains a reflected red box, below the real box.
    red_pixels = sum(on[i] > on[i+1]+25 and on[i] > off[i]+20
                     for i in range((h*2//3)*w*3, len(on), 3))
    assert red_pixels > 500, ('Scene reflection missing', red_pixels)
    shadowed, unshadowed = read('sun-on')[2], read('sun-off')[2]
    shadow_pixels = sum(unshadowed[i] > shadowed[i]+10 for i in range(len(shadowed)))
    assert shadow_pixels > 500, ('RT shadow visibility has no effect', shadow_pixels)
    assert read('raster') == read('unavailable'), 'Unavailable hardware did not preserve raster fallback'
    assert read('raster') == read('single-sided'), 'Double-sided front-face normals differ from glTF single-sided normals'
    mask = read('fog-mask')[2]
    assert mask == read('fog-tint')[2], 'Material RGB leaked into ray fog visibility'
    clear, solid = read('fog-clear')[2], read('fog-solid')[2]
    roi = [i for y in range(h//4, h*3//4) for x in range(w//4,w*3//4) for i in [(y*w+x)*3]]
    energies = [sum(data[i] for i in roi)/len(roi) for data in (solid, mask, clear)]
    assert energies[0]+1 < energies[1] < energies[2]-1, ('Alpha mask not respected by rays', energies)
    sparse = read('fog-stride2')[2]
    mae = sum(abs(mask[i]-sparse[i]) for i in roi)/len(roi)
    assert mae < 12, ('Sparse fog visibility error too large', mae)
    print('Ray image checks passed: reflected geometry pixels=', red_pixels,
          '; fog solid/mask/clear=', energies, '; stride2 ROI MAE=', mae)


if __name__ == '__main__':
    main(Path(sys.argv[1]))
