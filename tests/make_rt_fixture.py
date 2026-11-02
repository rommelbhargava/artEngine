"""Deterministic mirror floor and emissive box for hardware reflection tests."""
import json
from pathlib import Path
import struct
import sys


def main(folder, matte=False, single_sided=False, blend=False, occlusion=False, rough=False):
    folder.mkdir(parents=True, exist_ok=True)
    payload = bytearray()
    views, accessors, primitives = [], [], []

    def box(lo, hi, material):
        positions, normals, indices = [], [], []
        for axis in range(3):
            u, v = (axis + 1) % 3, (axis + 2) % 3
            for side in (0, 1):
                start = len(positions) // 3
                normal = [0, 0, 0]
                normal[axis] = side * 2 - 1
                for a, b in ((0, 0), (1, 0), (1, 1), (0, 1)):
                    p = list(lo)
                    p[axis] = hi[axis] if side else lo[axis]
                    p[u], p[v] = (hi[u] if a else lo[u]), (hi[v] if b else lo[v])
                    positions.extend(p)
                    normals.extend(normal)
                face = (0, 1, 2, 0, 2, 3) if side else (0, 2, 1, 0, 3, 2)
                indices.extend(start + i for i in face)
        first = len(accessors)
        for data, fmt, shape in ((positions, 'f', 'VEC3'), (normals, 'f', 'VEC3'), (indices, 'I', 'SCALAR')):
            block = struct.pack('<' + fmt * len(data), *data)
            views.append(dict(buffer=0, byteOffset=len(payload), byteLength=len(block)))
            payload.extend(block)
            item = dict(bufferView=len(views)-1, componentType=5126 if fmt == 'f' else 5125,
                        count=len(data)//(3 if shape == 'VEC3' else 1), type=shape)
            if data is positions:
                item.update(min=list(lo), max=list(hi))
            accessors.append(item)
        primitives.append(dict(attributes=dict(POSITION=first, NORMAL=first+1), indices=first+2, material=material))

    box((-.5, -.22, -.5), (.5, -.2, .5), 0)
    box((-.16, -.2, -.16), (.02, .08, .02), 1)
    if occlusion:
        box((-.12, -.15, -.38), (-.03, -.08, -.28), 1)
    scene = dict(asset=dict(version='2.0'), scene=0, scenes=[dict(nodes=[0])], nodes=[dict(mesh=0)],
                 meshes=[dict(primitives=primitives)], buffers=[dict(uri='mirror.bin', byteLength=len(payload))],
                 bufferViews=views, accessors=accessors, materials=[
                     dict(doubleSided=True, pbrMetallicRoughness=dict(baseColorFactor=[.85,.85,.85,1], metallicFactor=0 if matte else 1, roughnessFactor=.8 if matte else .045)),
                     dict(doubleSided=True, emissiveFactor=[1,0,0], pbrMetallicRoughness=dict(baseColorFactor=[.8,.02,.02,1], metallicFactor=0, roughnessFactor=.6))])
    (folder/'mirror.bin').write_bytes(payload)
    if rough:
        for material in scene["materials"]:
            material["pbrMetallicRoughness"]["roughnessFactor"] = 1
    if single_sided:
        for material in scene['materials']:
            material['doubleSided'] = False
    if blend:
        scene['materials'][1]['alphaMode'] = 'BLEND'
        scene['materials'][1]['pbrMetallicRoughness']['baseColorFactor'][3] = .5
    (folder/'mirror.gltf').write_text(json.dumps(scene), encoding='utf-8')


if __name__ == '__main__':
    main(Path(sys.argv[1]), '--matte' in sys.argv, '--single-sided' in sys.argv, '--blend' in sys.argv, '--occlusion' in sys.argv, '--rough' in sys.argv)
