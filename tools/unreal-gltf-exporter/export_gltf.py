"""Run inside Unreal Editor's Python environment. See README.md."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import sys
import uuid
from urllib.parse import unquote, urlsplit


def digest(path):
    h = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b''):
            h.update(block)
    return h.hexdigest()


def local_uri(folder, uri):
    if uri.startswith('data:'):
        return None
    parts = urlsplit(uri)
    if parts.scheme or parts.netloc or parts.query or parts.fragment:
        raise ValueError('Unsupported external URI: ' + uri)
    path = (folder / unquote(parts.path)).resolve()
    if folder.resolve() not in path.parents:
        raise ValueError('URI escapes export directory: ' + uri)
    return path


def inventory(folder):
    document = json.loads((folder / 'object.gltf').read_text(encoding='utf-8'))
    if document.get('asset', {}).get('version') != '2.0':
        raise ValueError('Expected glTF 2.0')
    for item in document.get('buffers', []) + document.get('images', []):
        if 'uri' in item:
            path = local_uri(folder, item['uri'])
            if path is not None:
                if not path.is_file() or path.stat().st_size == 0:
                    raise ValueError('Missing or empty dependency: ' + str(path))
                if 'byteLength' in item and path.stat().st_size < item['byteLength']:
                    raise ValueError('Truncated buffer: ' + str(path))
    return {p.relative_to(folder).as_posix(): digest(p)
            for p in sorted(folder.rglob('*')) if p.is_file() and p.name != 'complete.json'}


def complete(folder, identity):
    try:
        marker = json.loads((folder / 'complete.json').read_text(encoding='utf-8'))
        return marker['identity'] == identity and marker['files'] == inventory(folder)
    except (OSError, ValueError, KeyError, TypeError):
        return False


def folder_name(key):
    label = re.sub(r'[^a-zA-Z0-9_-]', '_', key.rsplit('/', 1)[-1])[:60]
    return label + '_' + hashlib.sha256(key.encode()).hexdigest()[:20]


def export_one(root, identity, callback):
    """Publish a complete directory; a crash never publishes a partial export."""
    destination = root / folder_name(identity['key'])
    if complete(destination, identity):
        return 'skipped'
    staging = root / '.staging' / (destination.name + '_' + uuid.uuid4().hex)
    staging.mkdir(parents=True)
    callback(staging / 'object.gltf')
    files = inventory(staging)
    marker = staging / 'complete.json'
    with marker.open('w', encoding='utf-8') as stream:
        json.dump({'identity': identity, 'files': files}, stream, indent=2)
        stream.flush()
        os.fsync(stream.fileno())
    # Retain old output for recovery. Run only one exporter per output directory.
    if destination.exists():
        archive = root / '.previous'
        archive.mkdir(exist_ok=True)
        destination.rename(archive / (destination.name + '_' + uuid.uuid4().hex))
    staging.rename(destination)
    return 'exported'


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output', required=True)
    parser.add_argument('--mode', choices=['actors', 'assets'], default='actors')
    parser.add_argument('--selected', action='store_true')
    parser.add_argument('--asset-root', default='/Game')
    parser.add_argument('--map', help='Optional map package path, e.g. /Game/Maps/Main')
    parser.add_argument('--revision', default='1', help='Change to invalidate completed exports')
    parser.add_argument('--options', help='JSON file of GLTFExportOptions properties')
    parser.add_argument('--limit', type=int, default=0, help='Maximum pending objects to attempt; 0 = all')
    args = parser.parse_args(argv)
    import unreal
    if not hasattr(unreal, 'GLTFExporter'):
        raise RuntimeError('Enable glTF Exporter and Python Editor Script Plugin, then restart Unreal')
    root = Path(args.output).expanduser().resolve()
    root.mkdir(parents=True, exist_ok=True)
    settings = json.loads(Path(args.options).read_text()) if args.options else {}
    options = unreal.GLTFExportOptions()
    for key, value in settings.items():
        options.set_editor_property(key, value)
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    if args.map and not levels.load_level(args.map):
        raise RuntimeError('Cannot load map ' + args.map)
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    if args.mode == 'actors':
        objects = actors.get_selected_level_actors() if args.selected else actors.get_all_level_actors()
    elif args.selected:
        objects = unreal.EditorUtilityLibrary.get_selected_assets()
    else:
        # Asset registry avoids loading every mesh before exporting the first one.
        registry = unreal.AssetRegistryHelpers.get_asset_registry()
        objects = [data for data in registry.get_assets_by_path(args.asset_root, recursive=True)
                   if str(data.asset_class_path.asset_name) in ('StaticMesh', 'SkeletalMesh')]
    jobs = []
    for obj in objects:
        if isinstance(obj, unreal.AssetData):
            key = str(obj.package_name) + '.' + str(obj.asset_name)
        else:
            if args.mode == 'assets' and not isinstance(obj, (unreal.StaticMesh, unreal.SkeletalMesh)):
                continue
            key = obj.get_path_name()
        jobs.append((key, obj))
    counts = dict(exported=0, skipped=0, failed=0)
    attempted = 0
    for key, obj in sorted(jobs, key=lambda item: item[0]):
        identity = dict(key=key, mode=args.mode, revision=args.revision,
                        options=settings, engine=unreal.SystemLibrary.get_engine_version())
        if complete(root / folder_name(key), identity):
            counts['skipped'] += 1
            continue
        if args.limit and attempted >= args.limit:
            break
        attempted += 1
        unreal.log('Exporting ' + key)
        try:
            def write(path):
                target = obj.get_asset() if isinstance(obj, unreal.AssetData) else obj
                if target is None:
                    raise RuntimeError('Failed to load ' + key)
                selected = {target} if args.mode == 'actors' else set()
                result = unreal.GLTFExporter.export_to_gltf(
                    world if args.mode == 'actors' else target, str(path), options, selected)
                if result is None or result is False:
                    raise RuntimeError('Unreal reported export failure')
                if getattr(result, 'errors', []):
                    raise RuntimeError(str(result.errors))
            status = export_one(root, identity, write)
            counts[status] += 1
        except Exception as error:
            counts['failed'] += 1
            unreal.log_error(key + ': ' + str(error))
    unreal.log('glTF export results: ' + json.dumps(counts))
    return counts


if __name__ == '__main__':
    main()
