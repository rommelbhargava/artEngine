"""Reassemble and validate saved batches without launching Unreal."""
import argparse
import json
from pathlib import Path

from scene_pack import atomic_json, pack
from validate_level import validate


def finalize(root):
    root = Path(root)
    source = json.loads((root / 'source-level.json').read_text())
    manifest = json.loads((root / 'batch-manifest.json').read_text())
    batches = manifest['batches']
    expected = {actor['path'] for actor in source['actors']}
    exported = [actor for batch in batches for actor in batch['actors']]
    if manifest['failed'] or len(exported) != len(expected) or set(exported) != expected:
        raise RuntimeError('Batches do not cover the complete source level. Resume Unreal export first.')
    level_name = source['map'].rsplit('/', 1)[-1]
    doc, objects = pack(root, batches, level_name)
    validation = validate(root / (level_name + '.gltf'), root / 'source-level.json')
    atomic_json(root / 'validation.json', validation)
    if validation['errors']:
        raise RuntimeError(str(validation['errors']))
    report = {'phase': 'complete', 'source_actor_count': source['actor_count'],
              'source_mesh_components': source['mesh_components'],
              'source_mesh_instances': source['mesh_instances'],
              'scene_roots': len(doc['scenes'][0]['nodes']), 'scene_nodes': len(doc.get('nodes', [])),
              'mesh_nodes': validation['mesh_placements'], 'meshes': validation['meshes'],
              'materials': validation['materials'], 'images': validation['images'],
              'objects': objects, 'limitations': source['note']}
    atomic_json(root / 'level-report.json', report)
    atomic_json(root / 'progress.json', {key: value for key, value in report.items() if key != 'objects'})
    print(json.dumps(validation, indent=2))


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('root')
    args = parser.parse_args()
    finalize(args.root)
