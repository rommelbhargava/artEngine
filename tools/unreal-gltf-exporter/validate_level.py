"""Check external payloads, node references, and source geometry coverage."""
import argparse
import json
from pathlib import Path
import struct
from urllib.parse import unquote


def validate(path, source_path=None):
    path = Path(path)
    doc = json.loads(path.read_text(encoding='utf-8'))
    errors = []
    warnings = []
    for kind in ('buffers', 'images'):
        for index, item in enumerate(doc.get(kind, [])):
            if 'uri' not in item or item['uri'].startswith('data:'):
                continue
            payload = path.parent / unquote(item['uri'])
            if not payload.is_file():
                errors.append('Missing %s %d: %s' % (kind, index, payload))
                continue
            if kind == 'buffers' and payload.stat().st_size < item['byteLength']:
                errors.append('Truncated buffer ' + str(payload))
            if kind == 'images' and payload.suffix.lower() == '.png':
                with payload.open('rb') as stream:
                    header = stream.read(24)
                if len(header) < 24 or header[:8] != b'\x89PNG\r\n\x1a\n':
                    errors.append('Invalid PNG header ' + str(payload))
                elif 0 in struct.unpack('>II', header[16:24]):
                    errors.append('Empty PNG ' + str(payload))

    def check(index, kind, location):
        if not isinstance(index, int) or index < 0 or index >= len(doc.get(kind, [])):
            errors.append('Invalid %s reference %r at %s' % (kind, index, location))

    for index, node in enumerate(doc.get('nodes', [])):
        for key, kind in (('mesh', 'meshes'), ('camera', 'cameras'), ('skin', 'skins')):
            if key in node:
                check(node[key], kind, 'node %d' % index)
        for child in node.get('children', []):
            check(child, 'nodes', 'node %d' % index)
    for mesh in doc.get('meshes', []):
        for primitive in mesh['primitives']:
            for accessor in primitive['attributes'].values():
                check(accessor, 'accessors', 'mesh attributes')
            if 'indices' in primitive:
                check(primitive['indices'], 'accessors', 'mesh indices')
            if 'material' in primitive:
                check(primitive['material'], 'materials', 'mesh material')
    for view in doc.get('bufferViews', []):
        check(view['buffer'], 'buffers', 'bufferView')
        buffer = doc['buffers'][view['buffer']]
        if view.get('byteOffset', 0) + view['byteLength'] > buffer['byteLength']:
            errors.append('bufferView exceeds buffer size')
    for accessor in doc.get('accessors', []):
        if 'bufferView' in accessor:
            check(accessor['bufferView'], 'bufferViews', 'accessor')
    for texture in doc.get('textures', []):
        if 'source' in texture:
            check(texture['source'], 'images', 'texture')
        if 'sampler' in texture:
            check(texture['sampler'], 'samplers', 'texture')
    roots = doc['scenes'][doc.get('scene', 0)].get('nodes', [])
    seen = set()
    active = set()
    mesh_placements = 0

    def visit(index):
        nonlocal mesh_placements
        check(index, 'nodes', 'scene hierarchy')
        if index in active:
            errors.append('Node cycle')
            return
        if index in seen:
            errors.append('Node has multiple parents or duplicate roots: ' + str(index))
            return
        seen.add(index)
        active.add(index)
        node = doc['nodes'][index]
        mesh_placements += int('mesh' in node)
        for child in node.get('children', []):
            visit(child)
        active.remove(index)
    for index in roots:
        visit(index)
    if source_path:
        source = json.loads(Path(source_path).read_text())
        if mesh_placements != source['mesh_instances']:
            errors.append('Geometry coverage mismatch: source %d, exported %d' % (source['mesh_instances'], mesh_placements))
    return {'errors': errors, 'warnings': warnings, 'mesh_placements': mesh_placements,
            'nodes': len(doc.get('nodes', [])), 'meshes': len(doc.get('meshes', [])),
            'materials': len(doc.get('materials', [])), 'images': len(doc.get('images', [])),
            'buffers': len(doc.get('buffers', []))}


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('gltf')
    parser.add_argument('--source')
    args = parser.parse_args()
    result = validate(args.gltf, args.source)
    print(json.dumps(result, indent=2))
    raise SystemExit(bool(result['errors']))
