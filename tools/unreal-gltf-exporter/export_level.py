"""Resumable native batch export, complete glTF scene, and separate object glTFs."""
import hashlib
import json
from pathlib import Path
import traceback

from export_gltf import complete, export_one, folder_name
from scene_pack import atomic_json, pack


def export_level(output, map_path, batch_size=512, revision='level-v2'):
    import unreal
    root = Path(output)
    root.mkdir(parents=True, exist_ok=True)
    levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    if not levels.load_level(map_path):
        raise RuntimeError('Failed to load map ' + map_path)
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    actors = list(unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors())
    options = unreal.GLTFExportOptions()
    # Native glTF PBR baking includes material inputs (including vertex-color use).
    for name, value in {
        'export_hidden_in_game': True, 'export_lights': True, 'export_cameras': True,
        'export_vertex_colors': False, 'export_lightmaps': False,
        'export_level_sequences': False, 'export_animation_sequences': False,
        'export_proxy_materials': False, 'use_mesh_quantization': False,
    }.items():
        options.set_editor_property(name, value)

    def sort_key(actor):
        meshes = actor.get_components_by_class(unreal.StaticMeshComponent)
        paths = []
        for component in meshes:
            mesh = component.get_editor_property('static_mesh')
            if mesh:
                paths.append(mesh.get_path_name())
        return (not bool(paths), tuple(sorted(paths)), actor.get_path_name())

    actors.sort(key=sort_key)
    records = []
    total_components = 0
    total_instances = 0
    for actor in actors:
        components = actor.get_components_by_class(unreal.StaticMeshComponent)
        geometry = []
        for component in components:
            mesh = component.get_editor_property('static_mesh')
            if mesh:
                count = component.get_instance_count() if isinstance(component, unreal.InstancedStaticMeshComponent) else 1
                geometry.append({'component': component.get_path_name(), 'mesh': mesh.get_path_name(), 'instances': count})
                total_instances += count
                total_components += 1
        records.append({'path': actor.get_path_name(), 'name': actor.get_actor_label(),
                        'class': actor.get_class().get_name(), 'geometry': geometry})
    plan = {'map': map_path, 'actor_count': len(actors), 'mesh_components': total_components,
            'mesh_instances': total_instances, 'actors': records,
            'note': 'All loaded actors included. Fog, post-processing, decals and Unreal logic have no equivalent in core glTF.'}
    atomic_json(root / 'source-level.json', plan)
    batches = []
    failed = []
    for offset in range(0, len(actors), batch_size):
        group = actors[offset:offset + batch_size]
        actor_paths = [actor.get_path_name() for actor in group]
        token = hashlib.sha256(json.dumps(actor_paths).encode()).hexdigest()[:16]
        key = 'batch_%04d_%s' % (offset // batch_size, token)
        identity = {'key': key, 'revision': revision, 'map': map_path,
                    'actors': actor_paths, 'engine': unreal.SystemLibrary.get_engine_version()}
        folder = folder_name(key)
        atomic_json(root / 'progress.json', {'phase': 'export', 'batch': offset // batch_size + 1,
                    'batches': (len(actors) + batch_size - 1) // batch_size,
                    'actors_processed': offset, 'actor_count': len(actors), 'failed': failed})
        try:
            def write(path):
                unreal.log('Exporting native batch %s: %d actors' % (key, len(group)))
                result = unreal.GLTFExporter.export_to_gltf(world, str(path), options, set(group))
                if result is None or result is False or getattr(result, 'errors', []):
                    raise RuntimeError('Native batch failed: ' + str(result))
            status = export_one(root / 'batches', identity, write)
            unreal.log('%s %s' % (key, status))
            batches.append({'folder': folder, 'actors': actor_paths, 'identity': identity})
        except Exception:
            failed.append({'batch': key, 'error': traceback.format_exc()})
            unreal.log_error(traceback.format_exc())
        atomic_json(root / 'batch-manifest.json', {'batches': batches, 'failed': failed})
    if failed:
        raise RuntimeError('%d batches failed; rerun to retry. See batch-manifest.json' % len(failed))
    atomic_json(root / 'progress.json', {'phase': 'assembling', 'actor_count': len(actors), 'batches': len(batches)})
    scene, objects = pack(root, batches, map_path.rsplit('/', 1)[-1])
    from validate_level import validate
    validation = validate(root / (map_path.rsplit('/', 1)[-1] + '.gltf'), root / 'source-level.json')
    atomic_json(root / 'validation.json', validation)
    if validation['errors']:
        raise RuntimeError('Level validation failed: ' + str(validation['errors']))
    report = {'phase': 'complete', 'source_actor_count': len(actors),
              'source_mesh_components': total_components, 'source_mesh_instances': total_instances,
              'scene_roots': len(scene['scenes'][0]['nodes']), 'scene_nodes': len(scene.get('nodes', [])),
              'mesh_nodes': sum('mesh' in node for node in scene.get('nodes', [])),
              'meshes': len(scene.get('meshes', [])), 'materials': len(scene.get('materials', [])),
              'images': len(scene.get('images', [])), 'objects': objects,
              'limitations': plan['note']}
    atomic_json(root / 'level-report.json', report)
    atomic_json(root / 'progress.json', {key: value for key, value in report.items() if key != 'objects'})
    unreal.log('Complete level export: ' + str(root))
    return report
