from pathlib import Path
import json,sys,struct
sys.dont_write_bytecode=True
from make_fog_fixture import main
p=Path(sys.argv[1]);main(p,leaf_canopy=True)
f=p/'room.gltf';j=json.loads(f.read_text());j['materials'][1]['name']='TreeLeaves';f.write_text(json.dumps(j))

# Match authored normals to the canopy's upward triangle winding.
a=j['accessors'][4];view=j['bufferViews'][a['bufferView']]
binary=p/j['buffers'][view['buffer']]['uri'];data=bytearray(binary.read_bytes())
for i in range(a['count']):struct.pack_into('<3f',data,view.get('byteOffset',0)+a.get('byteOffset',0)+i*12,0,1,0)
binary.write_bytes(data)

j['extensionsUsed']=j.get('extensionsUsed',[])+['KHR_materials_diffuse_transmission']
j['materials'][1].setdefault('extensions',{})['KHR_materials_diffuse_transmission']={'diffuseTransmissionFactor':.5,'diffuseTransmissionColorFactor':[.2,.8,.1]}
f.write_text(json.dumps(j))
