from pathlib import Path
import json,struct,sys
sys.dont_write_bytecode=True


root=Path(sys.argv[1]);root.mkdir(parents=True,exist_ok=True)
source=Path(sys.argv[2]);j=json.loads((source/'mirror.gltf').read_text());data=bytearray((source/'mirror.bin').read_bytes())
blocks=[([-0.5,-.3,-.5,-.5,-.3,.5,.5,-.3,.5,.5,-.3,-.5],'f','VEC3',5126),([0,1,0]*4,'f','VEC3',5126),([0,1,2,0,2,3],'I','SCALAR',5125)]
new=[]
for values,fmt,kind,ctype in blocks:
 offset=len(data);encoded=struct.pack('<'+fmt*len(values),*values);data.extend(encoded)
 j['bufferViews'].append({'buffer':0,'byteOffset':offset,'byteLength':len(encoded)})
 j['accessors'].append({'bufferView':len(j['bufferViews'])-1,'componentType':ctype,'count':len(values)//(3 if kind=='VEC3' else 1),'type':kind})
 if kind=='VEC3' and len(new)==0:j['accessors'][-1].update(min=[-.5,-.3,-.5],max=[.5,-.3,.5])
 new.append(len(j['accessors'])-1)
j['meshes'][0]['primitives']=j['meshes'][0]['primitives'][:1]
j['materials'].append({'doubleSided':False,'pbrMetallicRoughness':{'baseColorFactor':[.1,.1,.1,1],'metallicFactor':0,'roughnessFactor':1}})
j['meshes'][0]['primitives'].append({'attributes':{'POSITION':new[0],'NORMAL':new[1]},'indices':new[2],'material':len(j['materials'])-1})
j['buffers'][0]['byteLength']=len(data);j['buffers'][0]['uri']='mirror.bin'
(root/'mirror.bin').write_bytes(data)
(root/'backface.gltf').write_text(json.dumps(j))
j['materials'][-1]['alphaMode']='MASK';j['materials'][-1]['alphaCutoff']=.5;j['materials'][-1]['pbrMetallicRoughness']['baseColorFactor'][3]=0
(root/'reference.gltf').write_text(json.dumps(j))
