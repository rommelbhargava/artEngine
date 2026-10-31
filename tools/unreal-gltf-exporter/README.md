# Resumable Unreal glTF exporter

## Complete Cambodia level (recommended)

Run `Export-Cambodia.ps1` in PowerShell. It loads MyProject3 and the specified map,
enables its HDRIBackdrop dependency for the session, and exports all loaded actors.
The final import file is:

`D:\GLTFs\TemplesOfCambodia_01_01_Exterior\TemplesOfCambodia_01_01_Exterior.gltf`

Import that file to reconstruct the level. Geometry is in `meshes/*.bin`; PBR PNGs
are in `textures/*.png`. Keep these directories beside the glTF. The `objects/`
directory contains individual scene-root glTFs referencing those same payloads.
Each object file preserves its placement in the level. Prefabs retain their component
hierarchy and can contain multiple meshes. `source-level.json` inventories source
actors/components and `level-report.json` records exported node/resource counts.

The exporter uses Unreal's native world exporter in deterministic batches of up to
512 actors, preserving component transforms, material overrides, and Blueprint
geometry supported by that exporter. Related meshes are sorted together to reduce
repeated baking. Batches are independently verified and committed; restart the same
command after a crash to skip completed batches. The assembly step can also be rerun
without rebaking. Shared payloads are content-addressed so identical files are copied
only once into the final mesh/texture directories. Batch files remain as checkpoints.

An entire batch is the recovery unit; a crash during a batch retries that batch.
The final separate object files are produced during assembly. This is substantially
faster than repeatedly baking materials for thousands of individual repeated stones.

Reassemble saved batches outside Unreal with `python finalize_level.py OUTPUT_FOLDER`.
This verifies that the batches cover every inventoried actor and that the complete
scene contains the expected number of mesh placements. The assembly step omits
invalid source tangent attributes so glTF importers can regenerate tangent space;
any such repairs are recorded in `geometry-repairs.json`.

`validate_level.py LEVEL.gltf --source source-level.json` checks geometry coverage,
external mesh payloads, PNG headers, node hierarchy, and resource references.
For full Khronos validation, install the official `gltf-validator` npm package under
`.validator/package` and run `node validate_gltf.cjs LEVEL.gltf REPORT.json`.

The export includes hidden actors, lights, cameras, and HDRI geometry. Fog, decals,
post-processing, Unreal gameplay logic, and environment-lighting behavior do not have
equivalents in core glTF; this cannot reproduce the exact Unreal render in another
engine. Animation/level-sequence export is disabled in this static-level workflow.
Enable required project plugins and load required streamed levels/cells beforehand
when adapting it for other projects.

`export_level.export_level(output, map_path, batch_size=512, revision='level-v2')`
can be called in Unreal Python for another map. Change revision after source or
settings changes. Run only one export per destination. The original per-actor and
per-asset exporter below remains available.

An Unreal Editor Python tool for exporting each loaded level actor or each mesh asset
to its own glTF 2.0 directory. No third-party Python packages are needed.
Targets Unreal Engine 5.1+ APIs; verify with a small selection on your engine version.

## Setup and run

1. Enable **Python Editor Script Plugin** and **glTF Exporter** in your Unreal
   project's Plugins window, then restart the editor.
2. Save the map and assets. Open the desired map and load the actors you need.
3. Open Output Log, switch its command input to Python, and run:

```python
import sys; sys.path.insert(0, r'D:\git\artEngine\tools\unreal-gltf-exporter')
import export_gltf
export_gltf.main(['--output', r'D:\Exports\MyProject', '--mode', 'actors'])
```

After a crash, reopen the same project/map and run the same call. Verified completed
objects are skipped. An export that crashed or has missing/changed output files is retried.

For a first trial, select a few actors and use:

```python
export_gltf.main(['--output', r'D:\Exports\Trial', '--selected', '--limit', '3'])
```

For separate mesh assets throughout a content folder:

```python
export_gltf.main(['--output', r'D:\Exports\Meshes', '--mode', 'assets', '--asset-root', '/Game/Props'])
```

`--selected` in assets mode uses Content Browser selection. Assets mode supports
static and skeletal meshes, exports each asset once, and has no level placement.
Actors mode passes a singleton actor selection to Unreal's world exporter and
preserves the actor's world placement and exportable components. One actor can
contain multiple meshes. Non-geometric actors may produce glTFs without geometry.

Optional arguments:

| Argument | Meaning |
| --- | --- |
| `--map /Game/Maps/Main` | Load a map first; save your current work before using |
| `--revision 2` | Re-export objects after source content or export defaults change |
| `--options D:\export-options.json` | JSON object mapping Unreal GLTFExportOptions properties to values |
| `--limit 10` | Attempt at most ten pending objects in this run |

Options are applied with Unreal's `set_editor_property`; invalid properties fail
before export. JSON supports scalar properties; enum/struct properties require
adapting the Python options construction. Unspecified settings use Unreal's defaults.

## Recovery behavior

Each output directory contains `object.gltf`, its binary/texture dependencies, and
`complete.json`. The stable folder name combines an object name with a hash of its
Unreal path, avoiding collisions between duplicate labels. The record includes the
source path, revision, explicit options, engine version, and SHA-256 of output files.
The exporter validates glTF JSON and referenced local files before committing.
This is file integrity checking, not full Khronos glTF validation.

Exports are first written under `.staging`. A completed directory is published with
a directory rename on the same filesystem. Existing output being replaced moves to
`.previous`. Interrupted staging folders are retained for inspection and never count
as completed; you can delete `.staging` and `.previous` after stopping the exporter.
Run only one exporter per output directory. Normal process crashes are recoverable;
this does not guarantee durability during power loss or disk failure.

No automatic source-change detection is performed: increment `--revision` after
changing meshes, materials, transforms, source project, plugin, or implicit settings.
Use a different output directory for each project. Renamed actors/assets get new
folders; old exports are retained. Read-only completed files are hashed on every run,
which costs disk I/O but detects corruption without loading their mesh assets.

Only loaded actors in the current editor world are enumerated. Unloaded World
Partition cells, other maps, and unspawned content are not automatically exported.
Load desired cells/sublevels before running, or run separately per map. glTF cannot
represent every Unreal feature; materials, Blueprints, Nanite, foliage, landscapes,
and animation behavior depend on Unreal's exporter support and settings.

Python exceptions are logged and the loop continues; an Unreal process crash still
requires reopening the editor. A consistently crashing object will crash again on
retry: isolate it using selection and export remaining objects separately.

## Tests

Outside Unreal, from this folder:

```powershell
python -m unittest -v
```

Tests cover skip/resume, interrupted writes, corruption, revision changes, missing
dependencies, and unsafe URIs. Unreal integration must be verified in your editor:
export two actors, rerun to observe skips, remove a dependency, and rerun to observe
only that actor being exported again.

API reference: [Epic GLTFExporter Python documentation](https://dev.epicgames.com/documentation/en-us/unreal-engine/python-api/class/GLTFExporter?application_version=5.6).
