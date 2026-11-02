from pathlib import Path
import json,sys
sys.dont_write_bytecode=True
from make_rt_fixture import main
root=Path(sys.argv[1]);main(root,matte=True)
p=root/'mirror.gltf';j=json.loads(p.read_text())
j['materials'][0]['name']='Leaf_ThinTest'
j['materials'][0]['pbrMetallicRoughness']['baseColorFactor']=[.2,.8,.1,1]
j['materials'][1].pop('emissiveFactor',None)
p.write_text(json.dumps(j))

j['extensionsUsed']=j.get('extensionsUsed',[])+['KHR_materials_diffuse_transmission']
j['materials'][0].setdefault('extensions',{})['KHR_materials_diffuse_transmission']={'diffuseTransmissionFactor':.5,'diffuseTransmissionColorFactor':[.2,.8,.1]}
p.write_text(json.dumps(j))
