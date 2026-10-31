import collections
import json
from pathlib import Path
import unreal

try:
    level = '/Game/TemplesOfCambodia/Demo/Maps/TemplesOfCambodia_01_Exterior/TemplesOfCambodia_01_01_Exterior'
    unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).load_level(level)
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors()
    classes = collections.Counter()
    meshes = collections.Counter()
    for actor in actors:
        classes[actor.get_class().get_name()] += 1
        for comp in actor.get_components_by_class(unreal.StaticMeshComponent):
            mesh = comp.get_editor_property('static_mesh')
            if mesh:
                meshes[mesh.get_path_name()] += 1
    Path(r'D:\GLTFs\level-inspection.json').write_text(json.dumps({
        'actors': len(actors), 'classes': classes, 'meshes': meshes,
    }, indent=2))
finally:
    unreal.SystemLibrary.quit_editor()
