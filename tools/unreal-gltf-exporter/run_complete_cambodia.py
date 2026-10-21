import sys
from pathlib import Path
import traceback
import unreal

sys.path.insert(0, r'D:\git\artEngine\tools\unreal-gltf-exporter')
from export_level import export_level
from scene_pack import atomic_json

try:
    export_level(r'D:\GLTFs\TemplesOfCambodia_01_01_Exterior',
                 '/Game/TemplesOfCambodia/Demo/Maps/TemplesOfCambodia_01_Exterior/TemplesOfCambodia_01_01_Exterior')
except Exception:
    unreal.log_error(traceback.format_exc())
    atomic_json(Path(r'D:\GLTFs\TemplesOfCambodia_01_01_Exterior') / 'run-error.json',
                {'error': traceback.format_exc()})
finally:
    unreal.SystemLibrary.quit_editor()
