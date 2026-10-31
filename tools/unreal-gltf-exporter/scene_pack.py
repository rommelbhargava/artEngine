"""Combine native Unreal glTF batches and expose separate scene-root objects."""
import copy
import json
from pathlib import Path
from urllib.parse import quote, unquote
import hashlib
import os
import shutil
import math
import struct

ARRAYS = ('accessors', 'buffers', 'bufferViews', 'images', 'samplers', 'textures',
          'materials', 'meshes', 'cameras', 'nodes', 'skins', 'animations')


def repair_invalid_tangents(document, folder):
    """Let importers regenerate tangents if the source mesh contains invalid ones."""
    invalid = set()
    checked = set()
    repairs = []
    for mesh in document.get('meshes', []):
        for primitive in mesh['primitives']:
            index = primitive['attributes'].get('TANGENT')
            if index is None:
                continue
            if index not in checked:
                checked.add(index)
                accessor = document['accessors'][index]
                if accessor['componentType'] != 5126 or accessor['type'] != 'VEC4' or 'sparse' in accessor:
                    raise ValueError('Unsupported tangent encoding')
                view = document['bufferViews'][accessor['bufferView']]
                buffer = document['buffers'][view['buffer']]
                payload = folder / unquote(buffer['uri'])
                offset = view.get('byteOffset', 0) + accessor.get('byteOffset', 0)
                stride = view.get('byteStride', 16)
                with payload.open('rb') as stream:
                    stream.seek(offset)
                    data = stream.read((accessor['count'] - 1) * stride + 16)
                for vertex in range(accessor['count']):
                    x, y, z, w = struct.unpack_from('<4f', data, vertex * stride)
                    if not all(math.isfinite(v) for v in (x, y, z, w)) or abs(x*x + y*y + z*z - 1) > 0.0002 or w not in (-1, 1):
                        invalid.add(index)
                        break
            if index in invalid:
                del primitive['attributes']['TANGENT']
                repairs.append({'mesh': mesh.get('name'), 'action': 'Omitted invalid source tangent attribute; importer must regenerate tangents.'})
    return repairs


def atomic_json(path, value):
    path = Path(path)
    path.parent.mkdir(parents=True, exist_ok=True)
    temporary = path.with_suffix(path.suffix + '.tmp')
    temporary.write_text(json.dumps(value, separators=(',', ':')), encoding='utf-8')
    temporary.replace(path)


def remap(doc, maps, lights=None):
    def field(obj, key, kind):
        if key in obj:
            obj[key] = maps[kind][obj[key]]

    def texture_info(value):
        if isinstance(value, dict):
            for key, child in value.items():
                if key.endswith('Texture') and isinstance(child, dict) and 'index' in child:
                    field(child, 'index', 'textures')
                else:
                    texture_info(child)
        elif isinstance(value, list):
            for child in value:
                texture_info(child)

    for item in doc.get('accessors', []):
        field(item, 'bufferView', 'bufferViews')
        if 'sparse' in item:
            field(item['sparse']['indices'], 'bufferView', 'bufferViews')
            field(item['sparse']['values'], 'bufferView', 'bufferViews')
    for item in doc.get('bufferViews', []):
        field(item, 'buffer', 'buffers')
    for item in doc.get('images', []):
        field(item, 'bufferView', 'bufferViews')
    for item in doc.get('textures', []):
        field(item, 'source', 'images')
        field(item, 'sampler', 'samplers')
        for extension in item.get('extensions', {}).values():
            if isinstance(extension, dict):
                field(extension, 'source', 'images')
    for item in doc.get('materials', []):
        texture_info(item)
    for mesh in doc.get('meshes', []):
        for item in mesh['primitives']:
            field(item, 'indices', 'accessors')
            field(item, 'material', 'materials')
            item['attributes'] = {key: maps['accessors'][index] for key, index in item['attributes'].items()}
            for target in item.get('targets', []):
                for key in target:
                    target[key] = maps['accessors'][target[key]]
            if 'KHR_draco_mesh_compression' in item.get('extensions', {}):
                field(item['extensions']['KHR_draco_mesh_compression'], 'bufferView', 'bufferViews')
    for item in doc.get('nodes', []):
        for name, kind in (('mesh', 'meshes'), ('camera', 'cameras'), ('skin', 'skins')):
            field(item, name, kind)
        if 'children' in item:
            item['children'] = [maps['nodes'][index] for index in item['children']]
        light = item.get('extensions', {}).get('KHR_lights_punctual')
        if light is not None and lights is not None:
            light['light'] = lights[light['light']]
    for item in doc.get('skins', []):
        field(item, 'inverseBindMatrices', 'accessors')
        field(item, 'skeleton', 'nodes')
        item['joints'] = [maps['nodes'][index] for index in item['joints']]
    for item in doc.get('animations', []):
        for sampler in item['samplers']:
            field(sampler, 'input', 'accessors')
            field(sampler, 'output', 'accessors')
        for channel in item['channels']:
            field(channel['target'], 'node', 'nodes')
    for scene in doc.get('scenes', []):
        scene['nodes'] = [maps['nodes'][index] for index in scene.get('nodes', [])]
    return doc


def extract_object(doc, root):
    """Prune nodes and resources to one root, retaining native world transforms."""
    keep = {name: set() for name in ARRAYS}

    def visit(index):
        if index in keep['nodes']:
            return
        keep['nodes'].add(index)
        node = doc['nodes'][index]
        for child in node.get('children', []):
            visit(child)
        for key, kind in (('mesh', 'meshes'), ('camera', 'cameras'), ('skin', 'skins')):
            if key in node:
                keep[kind].add(node[key])
        if 'skin' in node:
            skin = doc['skins'][node['skin']]
            for joint in skin['joints']:
                visit(joint)
            if 'skeleton' in skin:
                visit(skin['skeleton'])

    def accessor(index):
        keep['accessors'].add(index)

    def texture_infos(value):
        if isinstance(value, dict):
            for key, child in value.items():
                if key.endswith('Texture') and isinstance(child, dict) and 'index' in child:
                    keep['textures'].add(child['index'])
                else:
                    texture_infos(child)
        elif isinstance(value, list):
            for child in value:
                texture_infos(child)

    visit(root)
    for index in keep['meshes']:
        for primitive in doc['meshes'][index]['primitives']:
            keep['accessors'].update(primitive['attributes'].values())
            if 'indices' in primitive:
                accessor(primitive['indices'])
            if 'material' in primitive:
                keep['materials'].add(primitive['material'])
            for target in primitive.get('targets', []):
                keep['accessors'].update(target.values())
    for index in keep['skins']:
        if 'inverseBindMatrices' in doc['skins'][index]:
            accessor(doc['skins'][index]['inverseBindMatrices'])
    for index, animation in enumerate(doc.get('animations', [])):
        if any(channel['target'].get('node') in keep['nodes'] for channel in animation['channels']):
            keep['animations'].add(index)
            for sampler in animation['samplers']:
                accessor(sampler['input'])
                accessor(sampler['output'])
    for index in keep['materials']:
        texture_infos(doc['materials'][index])
    for index in keep['textures']:
        texture = doc['textures'][index]
        if 'source' in texture:
            keep['images'].add(texture['source'])
        if 'sampler' in texture:
            keep['samplers'].add(texture['sampler'])
        for extension in texture.get('extensions', {}).values():
            if isinstance(extension, dict) and 'source' in extension:
                keep['images'].add(extension['source'])
    for index in keep['images']:
        if 'bufferView' in doc['images'][index]:
            keep['bufferViews'].add(doc['images'][index]['bufferView'])
    for index in keep['accessors']:
        item = doc['accessors'][index]
        if 'bufferView' in item:
            keep['bufferViews'].add(item['bufferView'])
        if 'sparse' in item:
            keep['bufferViews'].add(item['sparse']['indices']['bufferView'])
            keep['bufferViews'].add(item['sparse']['values']['bufferView'])
    for index in keep['bufferViews']:
        keep['buffers'].add(doc['bufferViews'][index]['buffer'])
    result = {key: copy.deepcopy(value) for key, value in doc.items() if key not in ARRAYS and key != 'scenes'}
    maps = {kind: {old: new for new, old in enumerate(sorted(indices))} for kind, indices in keep.items()}
    for kind in ARRAYS:
        if keep[kind]:
            result[kind] = [copy.deepcopy(doc[kind][index]) for index in sorted(keep[kind])]
    for animation in result.get('animations', []):
        animation['channels'] = [channel for channel in animation['channels']
                                 if channel['target'].get('node') in keep['nodes']]
    result['scenes'] = [{'nodes': [root]}]
    result['scene'] = 0
    return remap(result, maps)


def pack(root, batches, level_name):
    root = Path(root)
    combined = {'asset': {'version': '2.0', 'generator': 'artEngine resumable level exporter'},
                'scene': 0, 'scenes': [{'name': level_name, 'nodes': []}]}
    objects = []
    texture_cache = {}
    mesh_cache = {}
    lights = []
    repairs = []
    used, required = set(), set()
    for batch in batches:
        folder = root / 'batches' / batch['folder']
        document = json.loads((folder / 'object.gltf').read_text(encoding='utf-8'))
        repairs.extend(repair_invalid_tangents(document, folder))
        # Copy content-addressed payloads into obvious shared directories.
        for kind, directory, cache in (('buffers', 'meshes', mesh_cache), ('images', 'textures', texture_cache)):
            for item in document.get(kind, []):
                uri = item.get('uri')
                if not uri or uri.startswith('data:'):
                    continue
                source = folder / unquote(uri)
                cache_key = str(source.resolve())
                if cache_key not in cache:
                    from export_gltf import digest
                    target = root / directory / (digest(source) + source.suffix.lower())
                    target.parent.mkdir(parents=True, exist_ok=True)
                    if not target.exists():
                        shutil.copyfile(source, target)
                    cache[cache_key] = quote(target.relative_to(root).as_posix())
                item['uri'] = cache[cache_key]
        maps = {kind: {i: len(combined.get(kind, [])) + i for i in range(len(document.get(kind, [])))}
                for kind in ARRAYS}
        native_lights = document.get('extensions', {}).get('KHR_lights_punctual', {}).get('lights', [])
        light_map = {i: len(lights) + i for i in range(len(native_lights))}
        remap(document, maps, light_map)
        roots = document.get('scenes', [])[document.get('scene', 0)].get('nodes', [])
        combined['scenes'][0]['nodes'].extend(roots)
        for kind in ARRAYS:
            if document.get(kind):
                combined.setdefault(kind, []).extend(document[kind])
        lights.extend(native_lights)
        used.update(document.get('extensionsUsed', []))
        required.update(document.get('extensionsRequired', []))
        objects.extend(roots)
    if lights:
        combined['extensions'] = {'KHR_lights_punctual': {'lights': lights}}
    if used:
        combined['extensionsUsed'] = sorted(used)
    if required:
        combined['extensionsRequired'] = sorted(required)
    if repairs:
        combined['extras'] = {'source_geometry_repairs': repairs}
        atomic_json(root / 'geometry-repairs.json', repairs)
    atomic_json(root / (level_name + '.gltf'), combined)
    # Split each native scene root; all object files reference shared payloads.
    object_records = []
    for index in objects:
        node = combined['nodes'][index]
        document = extract_object(combined, index)
        for kind in ('buffers', 'images'):
            for item in document.get(kind, []):
                if 'uri' in item and not item['uri'].startswith('data:'):
                    item['uri'] = '../' + item['uri']
        import re
        name = re.sub(r'[^a-zA-Z0-9_-]', '_', node.get('name', 'object'))[:90]
        path = 'objects/' + name + '_' + str(index) + '.gltf'
        atomic_json(root / path, document)
        object_records.append({'name': node.get('name'), 'file': path})
    return combined, object_records
