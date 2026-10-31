"""Interactive Unreal project -> USDA level exporter (standard-library launcher)."""
import argparse
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile


def find_editor(project, override=None):
    if override:
        candidate = Path(override).expanduser().resolve()
        if candidate.is_dir():
            candidate /= 'Engine/Binaries/Win64/UnrealEditor-Cmd.exe'
        if not candidate.is_file():
            raise ValueError('Unreal editor not found: ' + str(candidate))
        return candidate
    association = json.loads(project.read_text(encoding='utf-8-sig')).get('EngineAssociation', '')
    roots = []
    if os.name == 'nt':
        import winreg
        for hive, key_name, value_name in (
            (winreg.HKEY_CURRENT_USER, r'Software\Epic Games\Unreal Engine\Builds', association),
            (winreg.HKEY_LOCAL_MACHINE, 'SOFTWARE\\EpicGames\\Unreal Engine\\' + association, 'InstalledDirectory'),
        ):
            try:
                with winreg.OpenKey(hive, key_name) as key:
                    roots.append(Path(winreg.QueryValueEx(key, value_name)[0]))
            except OSError:
                pass
    roots.append(Path(os.environ.get('ProgramFiles', r'C:\Program Files')) / 'Epic Games' / ('UE_' + association))
    for root in roots:
        candidate = root / 'Engine/Binaries/Win64/UnrealEditor-Cmd.exe'
        if candidate.is_file():
            return candidate
    raise ValueError('Cannot locate Unreal ' + association + '. Pass --editor PATH_TO_EDITOR_OR_ENGINE_ROOT.')


def run_worker(editor, project, config, session, plugins):
    config_file = session / (config['action'] + '-request.json')
    result_file = session / (config['action'] + '-result.json')
    config = dict(config, result=str(result_file))
    config_file.write_text(json.dumps(config), encoding='utf-8')
    environment = os.environ.copy()
    environment['UNREAL_USDA_REQUEST'] = str(config_file)
    worker = Path(__file__).with_name('unreal_worker.py').resolve()
    log = session / (config['action'] + '-unreal.log')
    command = [str(editor), str(project), '-EnablePlugins=' + ','.join(plugins),
               '-ExecutePythonScript=' + str(worker), '-unattended', '-nosplash',
               '-nosound', '-abslog=' + str(log)]
    if config['action'] == 'discover':
        command.append('-nullrhi')
    print('Running Unreal. Log: ' + str(log), flush=True)
    # The launcher remains attached until the owned editor process exits.
    process = subprocess.Popen(command, env=environment,
                               creationflags=getattr(subprocess, 'CREATE_NO_WINDOW', 0))
    try:
        last_progress = None
        while True:
            try:
                code = process.wait(timeout=10)
                break
            except subprocess.TimeoutExpired:
                if log.exists():
                    with log.open('rb') as stream:
                        stream.seek(max(0, log.stat().st_size - 65536))
                        lines = stream.read().decode('utf-8', errors='replace').splitlines()
                    progress = [line.split('LogPython: ', 1)[1] for line in lines
                                if 'LogPython: ' in line and any(word in line for word in ('Exporting ', 'Starting export', 'Skipping '))]
                    if progress and progress[-1] != last_progress:
                        last_progress = progress[-1]
                        print('  ' + last_progress, flush=True)
    except KeyboardInterrupt:
        process.terminate()
        process.wait()
        raise
    if not result_file.is_file():
        raise RuntimeError('Unreal exited without a result (code %s). See %s' % (code, log))
    result = json.loads(result_file.read_text(encoding='utf-8'))
    if code != 0 or not result.get('ok'):
        raise RuntimeError(result.get('error', 'Unreal exited with code ' + str(code)) + '\nLog: ' + str(log))
    return result


def choose_level(levels, requested=None, input_fn=input):
    if not levels:
        raise ValueError('No levels were found in the project asset registry.')
    levels = sorted(levels)
    if requested:
        matches = [level for level in levels if level == requested or level.rsplit('/', 1)[-1] == requested]
        if len(matches) != 1:
            raise ValueError('Level name is missing or ambiguous. Use the full /Game/... package path.')
        return matches[0]
    print('\nAvailable levels:')
    for index, level in enumerate(levels, 1):
        print('  %d. %s' % (index, level))
    while True:
        answer = input_fn('\nSelect a level number (q to cancel): ').strip()
        if answer.lower() in ('q', 'quit'):
            raise KeyboardInterrupt
        try:
            index = int(answer)
            if 1 <= index <= len(levels):
                return levels[index - 1]
        except ValueError:
            pass
        print('Enter a number from 1 to %d.' % len(levels))


def parser():
    result = argparse.ArgumentParser(description=__doc__)
    result.add_argument('--uproject', required=True, type=Path)
    result.add_argument('--output', type=Path, help='Export base folder; defaults to PROJECT/Saved/USDAExports')
    result.add_argument('--editor', help='UnrealEditor-Cmd.exe or Unreal engine root; otherwise autodetected')
    result.add_argument('--level', help='Skip the picker with a full package path or unique level name')
    result.add_argument('--list-levels', action='store_true')
    result.add_argument('--lod-min', type=int, default=0)
    result.add_argument('--lod-max', type=int, default=7, help='Highest LOD index, clamped by Unreal to available LODs')
    result.add_argument('--texture-size', type=int, default=1024, help='Baked material texture resolution')
    result.add_argument('--no-bake-materials', action='store_true')
    result.add_argument('--source-mesh-data', action='store_true', help='Prefer source mesh data instead of render LOD data')
    result.add_argument('--force', action='store_true', help='Re-export assets even if Unreal finds them unchanged')
    result.add_argument('--plugin', action='append', default=[], help='Additional plugin to enable for this session; repeatable')
    result.add_argument('--smoke-test', action='store_true', help=argparse.SUPPRESS)
    result.add_argument('--smoke-mesh', default='/Engine/BasicShapes/Cube.Cube', help=argparse.SUPPRESS)
    return result


def main(argv=None):
    args = parser().parse_args(argv)
    project = args.uproject.expanduser().resolve()
    if project.suffix.lower() != '.uproject' or not project.is_file():
        raise ValueError('Provide an existing .uproject file.')
    if not 0 <= args.lod_min <= args.lod_max <= 7:
        raise ValueError('LOD indices must satisfy 0 <= lod-min <= lod-max <= 7.')
    if not 1 <= args.texture_size <= 16384:
        raise ValueError('Texture size must be between 1 and 16384.')
    editor = find_editor(project, args.editor)
    output = (args.output or project.parent / 'Saved/USDAExports').expanduser().resolve()
    session = Path(tempfile.mkdtemp(prefix='unreal-usda-'))
    plugins = list(dict.fromkeys(['PythonScriptPlugin', 'EditorScriptingUtilities', 'USDImporter'] + args.plugin))
    print('Project: ' + str(project))
    print('Editor: ' + str(editor))
    result = run_worker(editor, project, {'action': 'discover'}, session, plugins)
    levels = result['levels']
    if args.list_levels:
        for level in sorted(levels):
            print(level)
        return 0
    level = '/Temp/USDAExporterSmoke' if args.smoke_test else choose_level(levels, args.level)
    # Preserve package hierarchy to distinguish maps with identical names.
    target = output.joinpath(*level.strip('/').split('/'))
    target.mkdir(parents=True, exist_ok=True)
    lock_path = target / '.export.lock'
    try:
        lock_fd = os.open(str(lock_path), os.O_CREAT | os.O_EXCL | os.O_WRONLY)
    except FileExistsError:
        raise RuntimeError('Export lock exists: %s. If no exporter is running, remove it after a crash.' % lock_path)
    try:
        with os.fdopen(lock_fd, 'w') as lock:
            json.dump({'pid': os.getpid(), 'project': str(project), 'level': level}, lock)
        print('\nExporting ' + level + '\nDestination: ' + str(target), flush=True)
        config = dict(action='smoke' if args.smoke_test else 'export', level=level,
                      output=str(target), project=str(project), lod_min=args.lod_min,
                      lod_max=args.lod_max, texture_size=args.texture_size,
                      bake_materials=not args.no_bake_materials,
                      source_mesh_data=args.source_mesh_data, force=args.force, smoke_mesh=args.smoke_mesh)
        result = run_worker(editor, project, config, session, plugins)
        print('\nExport complete: ' + result['stage'])
        print('Report: ' + str(target / 'export-report.json'))
        return 0
    finally:
        lock_path.unlink(missing_ok=True)


if __name__ == '__main__':
    try:
        raise SystemExit(main())
    except KeyboardInterrupt:
        print('\nCancelled. Completed native asset exports remain available for the next run.', file=sys.stderr)
        raise SystemExit(130)
    except Exception as error:
        print('ERROR: ' + str(error), file=sys.stderr)
        raise SystemExit(1)
