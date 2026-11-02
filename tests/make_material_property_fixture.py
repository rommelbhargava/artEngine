from pathlib import Path
import json,sys,shutil
root=Path(sys.argv[1]);root.mkdir(parents=True,exist_ok=True)
source=Path(sys.argv[2]);j=json.loads((source/'mirror.gltf').read_text())
j['meshes'][0]['primitives']=j['meshes'][0]['primitives'][:1]
shutil.copyfile(source/'mirror.bin',root/'mirror.bin')
j['buffers'][0]['uri']='mirror.bin'
for name,factor,color,thickness in [('zero',0,[1,1,1],0),('quarter',.25,[1,1,1],0),('full',1,[1,1,1],0),('red',1,[1,0,0],0),('blue',1,[0,0,1],0),('absorbed',1,[1,1,1],.01)]:
 m=j['materials'][0];m['name']='OpaqueLookingArbitraryName'
 m['extensions']={'KHR_materials_diffuse_transmission':{'diffuseTransmissionFactor':factor,'diffuseTransmissionColorFactor':color},'KHR_materials_volume':{'thicknessFactor':thickness,'attenuationColor':[.25,.25,.25],'attenuationDistance':.01}}
 (root/(name+'.gltf')).write_text(json.dumps(j))
