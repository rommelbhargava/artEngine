# Unreal → USDA level exporter

Pass a `.uproject`, choose a numbered level, and export its USD stage with separate
mesh/material assets, baked textures, and available mesh LOD variants.

## Run

Requires Windows, Python 3.9+, and the Unreal Editor version associated with the
project. No external Python packages are required. Tested with Unreal 5.6.1; the
worker uses Epic's bundled `usd_unreal` exporter, which may change between versions.

From `D:\git\artEngine\tools`:

```powershell
python .\unreal-usda-exporter\export_usda.py --uproject "C:\Users\rommel\Documents\Unreal Projects\MyProject3\MyProject3.uproject" --output "D:\USDAExports" --plugin HDRIBackdrop
```

Or use the PowerShell wrapper:

```powershell
.\unreal-usda-exporter\Export-USDA.ps1 -UProject "C:\Users\rommel\Documents\Unreal Projects\MyProject3\MyProject3.uproject" -Output "D:\USDAExports" -Plugin HDRIBackdrop
```

The program starts an isolated Unreal process to query the asset registry, prints
available levels, and prompts for a number. It then starts an isolated export
process and waits until it finishes. Save your work in any existing editor before
running; the tool exports saved content and does not save source maps or assets.

`HDRIBackdrop` is needed for this particular Cambodia map's sky actor. Omit it for
projects that do not need it. Required project plugins must be installed. Python,
Editor Scripting Utilities, and USD Importer are enabled for the launched session;
the `.uproject` plugin list is not edited.

If `python` resolves to a broken Windows Store alias, use the wrapper. It skips
Store aliases, checks installed Python commands, and can fall back to the local
Codex bundled runtime when available. It also accepts `-Python PATH_TO_PYTHON_EXE`.

## Options

| Python option | Behavior |
| --- | --- |
| `--uproject FILE` | Required Unreal project |
| `--output FOLDER` | Base output folder; default: `PROJECT/Saved/USDAExports` |
| `--editor PATH` | Engine root or `UnrealEditor-Cmd.exe`; otherwise resolved from project association/Windows registry |
| `--list-levels` | Print level package paths and exit |
| `--level /Game/Maps/Main` | Export directly without prompting; a unique short name also works |
| `--lod-min 0 --lod-max 7` | Requested existing mesh LOD range; Unreal clamps it to each asset's available LODs |
| `--texture-size 1024` | Default material bake resolution |
| `--no-bake-materials` | Retain Unreal material references without portable baked Preview Surface materials |
| `--source-mesh-data` | Prefer source geometry; default uses render LOD geometry |
| `--force` | Re-export unchanged assets too; use after deleting/corrupting payloads |
| `--plugin NAME` | Enable another installed plugin for the session; repeatable |

The wrapper exposes `-UProject`, `-Output`, `-Editor`, `-Level`, `-LodMin`, `-LodMax`,
`-TextureSize`, `-ListLevels`, `-Force`, `-Plugin`, and `-Python`.

## Output and import

The output preserves the map's package hierarchy, avoiding collisions between
levels with the same short name:

```text
D:\USDAExports\Game\Maps\Main\
  Main.usda                  # Open/import this stage
  Assets\
    Mesh.usda                # Mesh asset and LOD variants
    Mesh_payload.usda        # Referenced geometry
    Material.usda            # Baked UsdPreviewSurface material
    Textures\*.png
  export-request.json
  export-report.json
  status.json
```

Keep the directory tree together: the root stage composes asset files through
relative USD references and payloads. Native sublevel/material-override layers may
also be present. The `_building_...` names on supporting layers are intentional;
the root stage is published to the final level name only after dependency checks.

All authored USD layers and mesh payloads use USDA. Asset meshes are exported once
and referenced by level actors; this retains placements, native USD instancing,
and supported component/material overrides. Textures are baked by Unreal for
portable USD Preview Surface shading. This is a static scene export, not an
animation/Level Sequence export. It does not recreate every Unreal shader, fog,
post effect, or Blueprint behavior.

Available LOD meshes are authored using Unreal's USD LOD variants. The exporter
does not generate missing LODs. Camera-distance switching is the consuming
application's responsibility. Render-data export can use Nanite fallback meshes;
USD does not carry the Nanite runtime hierarchy. `--source-mesh-data` changes this
tradeoff but may not expose the same generated render LODs.

## Resume, validation, and limitations

Rerun the same project/level/output after an interrupted export. Epic's native
exporter writes assets independently and uses embedded source/options hashes to
reuse compatible unchanged assets. Only the scene stage is always rebuilt. This
is asset-level recovery, not an independent checkpoint for each actor instance.
The final stage is opened with OpenUSD, its dependencies are checked, and LOD
variants are inventoried in `export-report.json` before success is reported.

A `.export.lock` prevents concurrent exports into the same destination. It is
normally removed automatically. If the launcher itself is killed, verify no export
is still running before removing a stale lock. A previous successful stage remains
available while a new root stage is built; consult `status.json` for the current run.

Missing/corrupted existing asset payloads cause dependency validation to fail;
rerun with `--force` to regenerate them. Keep the Unreal logs printed by the
launcher when diagnosing missing plugins/assets or an engine crash. Do not rely on
the report's mesh-prim count as an actor count: instances, multiple components,
and selected LOD variants change those counts.

The native exporter streams ordinary sublevels before collection. World Partition
and Data Layer loading support depends on the installed Unreal version; this tool
does not independently force-load every partition cell or claim cell coverage.
Use it on supported saved levels and inspect the output/report before relying on
a partitioned-world export.

## Validation tests

```powershell
python -m unittest discover -s .\unreal-usda-exporter -v
```

The launcher tests cover level selection, ambiguous names, engine overrides,
argument boundaries, failed Unreal processes, and invalid LOD ranges.
An internal `--smoke-test` option exports an unsaved cube scene. Add
`--smoke-mesh /Game/Path/Mesh.Mesh` to test an existing mesh with multiple LODs.
`--smoke-mesh auto` chooses a small existing multi-LOD mesh from the registry.
Use an isolated output folder for it; source meshes are not modified.
