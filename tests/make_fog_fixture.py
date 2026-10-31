"""Generate a small glTF room with roof slits for real sun-shaft tests."""
import json
import pathlib
import struct
import sys
import zlib


def main(folder, sky_proxy=False, leaf_canopy=False, alternate_tint=False, canopy_alpha=None):
    folder.mkdir(parents=True, exist_ok=True)
    positions, normals, indices = [], [], []

    def box(lo, hi):
        for axis in range(3):
            u, v = (axis + 1) % 3, (axis + 2) % 3
            for side in (0, 1):
                start = len(positions) // 3
                normal = [0, 0, 0]
                normal[axis] = side * 2 - 1
                for a, b in ((0, 0), (1, 0), (1, 1), (0, 1)):
                    point = list(lo)
                    point[axis] = hi[axis] if side else lo[axis]
                    point[u] = hi[u] if a else lo[u]
                    point[v] = hi[v] if b else lo[v]
                    positions.extend(point)
                    normals.extend(normal)
                face = (0, 1, 2, 0, 2, 3) if side else (0, 2, 1, 0, 3, 2)
                indices.extend(start + i for i in face)

    box((-.5, -.22, -.5), (.5, -.2, .5))
    box((-.5, -.2, -.5), (.5, .3, -.48))
    box((-.5, -.2, -.5), (-.48, .3, .5))
    box((.48, -.2, -.5), (.5, .3, .5))
    if not leaf_canopy:
        for left, right in ((-.5, -.25), (-.18, .05), (.12, .3), (.37, .5)):
            box((left, .3, -.5), (right, .32, .5))
    payload = bytearray()
    views = []
    for data, fmt in ((positions, 'f'), (normals, 'f'), (indices, 'I')):
        block = struct.pack('<' + fmt * len(data), *data)
        views.append({'buffer': 0, 'byteOffset': len(payload), 'byteLength': len(block)})
        payload.extend(block)
    scene = {
        'asset': {'version': '2.0', 'generator': 'artEngine sun-shaft fixture'},
        'scene': 0, 'scenes': [{'nodes': [0]}], 'nodes': [{'mesh': 0}],
        'buffers': [{'uri': 'room.bin', 'byteLength': len(payload)}], 'bufferViews': views,
        'accessors': [
            {'bufferView': 0, 'componentType': 5126, 'count': len(positions) // 3,
             'type': 'VEC3', 'min': [min(positions[a::3]) for a in range(3)],
             'max': [max(positions[a::3]) for a in range(3)]},
            {'bufferView': 1, 'componentType': 5126, 'count': len(normals) // 3, 'type': 'VEC3'},
            {'bufferView': 2, 'componentType': 5125, 'count': len(indices), 'type': 'SCALAR'}],
        'materials': [{'doubleSided': True, 'pbrMetallicRoughness': {
            'baseColorFactor': [.55, .55, .55, 1], 'metallicFactor': 0, 'roughnessFactor': 1}}],
        'meshes': [{'name': 'SM_SkySphere' if sky_proxy else 'FogTestRoom',
                    'primitives': [{'attributes': {'POSITION': 0, 'NORMAL': 1}, 'indices': 2, 'material': 0}]}]}
    if leaf_canopy:
        canopy = (([-.5, .3, -.5, .5, .3, -.5, .5, .3, .5, -.5, .3, .5], 'f', 'VEC3', 5126),
                  ([0, -1, 0] * 4, 'f', 'VEC3', 5126),
                  ([0, 0, 1, 0, 1, 1, 0, 1], 'f', 'VEC2', 5126),
                  ([0, 2, 1, 0, 3, 2], 'I', 'SCALAR', 5125))
        for data, fmt, shape, component in canopy:
            block = struct.pack('<' + fmt * len(data), *data)
            view = len(views)
            views.append({'buffer': 0, 'byteOffset': len(payload), 'byteLength': len(block)})
            payload.extend(block)
            accessor = {'bufferView': view, 'componentType': component,
                        'count': len(data) // {'VEC3': 3, 'VEC2': 2, 'SCALAR': 1}[shape], 'type': shape}
            if view == 3:
                accessor.update({'min': [-.5, .3, -.5], 'max': [.5, .3, .5]})
            scene['accessors'].append(accessor)
        scene['meshes'][0]['primitives'].append({'attributes': {'POSITION': 3, 'NORMAL': 4, 'TEXCOORD_0': 5}, 'indices': 6, 'material': 1})
        scene['materials'].append({'doubleSided': True, 'alphaMode': 'MASK', 'alphaCutoff': .5,
                                  'pbrMetallicRoughness': {'baseColorTexture': {'index': 0}, 'metallicFactor': 0, 'roughnessFactor': 1}})
        scene['images'] = [{'uri': 'leaves.png'}]
        scene['textures'] = [{'source': 0}]
        size = 256
        rgb = (210, 30, 170) if alternate_tint else (20, 180, 35)
        rows = bytearray()
        for y in range(size):
            rows.append(0)
            for x in range(size):
                a, b = x % 8 - 3.5, y % 8 - 3.5
                alpha = 255 if ((a + b * .45) / 3) ** 2 + (b / 2) ** 2 < 1 else 0
                if canopy_alpha is not None:
                    alpha = canopy_alpha
                rows.extend((*rgb, alpha))
        def chunk(kind, data):
            return struct.pack('>I', len(data)) + kind + data + struct.pack('>I', zlib.crc32(kind + data) & 0xffffffff)
        png = b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', size, size, 8, 6, 0, 0, 0))
        png += chunk(b'IDAT', zlib.compress(rows)) + chunk(b'IEND', b'')
        (folder / 'leaves.png').write_bytes(png)
        scene['buffers'][0]['byteLength'] = len(payload)
    (folder / 'room.bin').write_bytes(payload)
    (folder / 'room.gltf').write_text(json.dumps(scene), encoding='utf-8')
    print(folder / 'room.gltf')


if __name__ == '__main__':
    main(pathlib.Path(sys.argv[1]), '--sky-proxy' in sys.argv[2:], '--leaf-canopy' in sys.argv[2:], '--alternate-tint' in sys.argv[2:],
         0 if '--canopy-clear' in sys.argv else 255 if '--canopy-solid' in sys.argv else None)
