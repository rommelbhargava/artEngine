"""Executed in an isolated Unreal Editor process, never in regular Python."""
import hashlib
import json
import os
from pathlib import Path
import traceback
import time

import unreal


def write_json(path, value):
    path = Path(path)
    temporary = path.with_suffix(path.suffix + '.tmp')
    temporary.write_text(json.dumps(value, indent=2), encoding='utf-8')
    temporary.replace(path)


def discover():
    registry = unreal.AssetRegistryHelpers.get_asset_registry()
    registry.search_all_assets(synchronous_search=True)
    levels = sorted({str(asset.package_name) for asset in registry.get_assets_by_class(
        unreal.TopLevelAssetPath('/Script/Engine', 'World'), search_sub_classes=True)
        if not str(asset.package_name).startswith(('/Engine/', '/Temp/'))})
    return {'ok': True, 'levels': levels, 'engine': unreal.SystemLibrary.get_engine_version()}


def inspect_usd(stage_path):
    from pxr import Sdf, Usd, UsdGeom, UsdUtils
    stage = Usd.Stage.Open(str(stage_path))
    if not stage or not stage.GetDefaultPrim():
        raise RuntimeError('USD stage is missing or has no default prim.')
    layers, assets, unresolved = UsdUtils.ComputeAllDependencies(Sdf.AssetPath(str(stage_path)))
    # Unreal-context material source assets are native /Game/... references,
    # not external USD files. The baked universal render context is portable.
    unreal_references, missing = [], []
    for asset in unresolved:
        if unreal.EditorAssetLibrary.does_asset_exist(str(asset)):
            unreal_references.append(str(asset))
        else:
            missing.append(str(asset))
    if missing:
        raise RuntimeError('Unresolved USD dependencies: ' + json.dumps(missing))
    prims = list(stage.Traverse())
    variants = []
    for layer in layers:
        layer_stage = Usd.Stage.Open(layer, load=Usd.Stage.LoadNone)
        if layer_stage:
            for prim in layer_stage.Traverse():
                for name in prim.GetVariantSets().GetNames():
                    if 'lod' in name.lower():
                        variants.append({'layer': layer.identifier, 'prim': str(prim.GetPath()),
                                         'set': name, 'variants': prim.GetVariantSet(name).GetVariantNames()})
    return {'prim_count': len(prims), 'mesh_prim_count_selected_lods': sum(bool(UsdGeom.Mesh(p)) for p in prims),
            'usd_layers': [layer.identifier for layer in layers],
            'external_assets': [str(asset) for asset in assets],
            'unreal_context_references': unreal_references, 'lod_variant_sets': variants}


def export(config):
    from usd_unreal.exporting_utils import UsdExportContext
    from usd_unreal import level_exporter
    root = Path(config['output'])
    root.mkdir(parents=True, exist_ok=True)
    request_path = root / 'export-request.json'
    if request_path.exists():
        previous = json.loads(request_path.read_text())
        if any(previous.get(key) != config[key] for key in ('project', 'level')):
            raise RuntimeError('Output folder belongs to another project or level. Choose a new --output.')
    write_json(request_path, config)
    write_json(root / 'status.json', {'phase': 'running', 'level': config['level']})

    if config['action'] == 'smoke':
        world = unreal.EditorLoadingAndSavingUtils.new_blank_map(False)
        actor = unreal.get_editor_subsystem(unreal.EditorActorSubsystem).spawn_actor_from_class(
            unreal.StaticMeshActor, unreal.Vector(100, 200, 300))
        smoke_mesh = config['smoke_mesh']
        if smoke_mesh == 'auto':
            registry = unreal.AssetRegistryHelpers.get_asset_registry()
            registry.search_all_assets(synchronous_search=True)
            candidates = []
            for data in registry.get_assets_by_class(unreal.TopLevelAssetPath('/Script/Engine', 'StaticMesh')):
                lods = data.get_tag_value('LODs')
                triangles = data.get_tag_value('Triangles')
                if lods and triangles and int(lods) > 1:
                    candidates.append((int(triangles), str(data.package_name) + '.' + str(data.asset_name)))
            if not candidates:
                raise RuntimeError('No existing multi-LOD mesh found for smoke test.')
            smoke_mesh = min(candidates)[1]
        mesh = unreal.load_asset(smoke_mesh)
        if not isinstance(mesh, unreal.StaticMesh):
            raise RuntimeError('Smoke test requires an existing StaticMesh asset.')
        actor.static_mesh_component.set_static_mesh(mesh)
        actor.set_actor_label('USDAExporterSmokeMesh')
    else:
        if not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).load_level(config['level']):
            raise RuntimeError('Could not load ' + config['level'])
        world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    name = config['level'].rsplit('/', 1)[-1]
    stage_path = root / (name + '.usda')
    building_path = root / ('_building_' + name + '.usda')
    # Never accept a root layer left by an earlier failed attempt as new success.
    building_path.unlink(missing_ok=True)
    context = UsdExportContext()
    context.world = world
    context.root_layer_path = str(building_path)
    context.scene_file_extension = '.usda'
    context.automated = True
    options = context.options
    inner = options.get_editor_property('inner')
    inner.set_editor_property('selection_only', False)
    inner.set_editor_property('levels_to_ignore', set())
    inner.set_editor_property('export_sublayers', True)
    inner.set_editor_property('ignore_sequencer_animations', True)
    inner.set_editor_property('asset_folder', unreal.DirectoryPath(str(root / 'Assets')))
    mesh_options = inner.get_editor_property('asset_options')
    mesh_options.set_editor_property('lowest_mesh_lod', config['lod_min'])
    mesh_options.set_editor_property('highest_mesh_lod', config['lod_max'])
    mesh_options.set_editor_property('export_static_mesh_source_data', config['source_mesh_data'])
    mesh_options.set_editor_property('use_payload', True)
    mesh_options.set_editor_property('payload_format', 'usda')
    mesh_options.set_editor_property('bake_materials', config['bake_materials'])
    baking = mesh_options.get_editor_property('material_baking_options')
    baking.set_editor_property('default_texture_size', unreal.IntPoint(config['texture_size'], config['texture_size']))
    baking.set_editor_property('textures_dir', unreal.DirectoryPath(str(root / 'Assets/Textures')))
    mesh_options.set_editor_property('material_baking_options', baking)
    inner.set_editor_property('asset_options', mesh_options)
    options.set_editor_property('inner', inner)
    options.set_editor_property('re_export_identical_assets', config['force'])
    options.set_editor_property('re_export_identical_levels_and_sequences', True)
    level_exporter.export(context)
    if not building_path.is_file():
        raise RuntimeError('Native USD exporter did not create the root layer. Inspect the Unreal log.')
    validation = inspect_usd(building_path)
    building_path.replace(stage_path)
    # Reopen after publishing to check that all relative references still resolve.
    validation = inspect_usd(stage_path)
    report = {'ok': True, 'stage': str(stage_path), 'project': config['project'],
              'level': config['level'], 'engine': unreal.SystemLibrary.get_engine_version(),
              'lod_min': config['lod_min'], 'lod_max': config['lod_max'],
              'baked_materials': config['bake_materials'], **validation}
    write_json(root / 'export-report.json', report)
    write_json(root / 'status.json', {'phase': 'complete', 'stage': str(stage_path)})
    return report


def main():
    config = json.loads(Path(os.environ['UNREAL_USDA_REQUEST']).read_text(encoding='utf-8'))
    try:
        result = discover() if config['action'] == 'discover' else export(config)
    except Exception:
        result = {'ok': False, 'error': traceback.format_exc()}
        unreal.log_error(result['error'])
        if config.get('output'):
            write_json(Path(config['output']) / 'status.json', {'phase': 'failed', **result})
    write_json(config['result'], result)
    # Allow editor/render background work to drain through normal ticks before
    # shutdown, rather than requesting exit during the startup-script callback.
    deadline = time.monotonic() + 5.0
    handle = []

    def quit_after_ticks(delta):
        if time.monotonic() >= deadline:
            unreal.unregister_slate_post_tick_callback(handle[0])
            unreal.SystemLibrary.quit_editor()

    handle.append(unreal.register_slate_post_tick_callback(quit_after_ticks))


if __name__ == '__main__':
    main()
