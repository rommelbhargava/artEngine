from pathlib import Path
import json,sys,shutil,struct
from PIL import Image
root=Path(sys.argv[1]);root.mkdir(parents=True,exist_ok=True)
source=Path(sys.argv[2]);j=json.loads((source/'mirror.gltf').read_text())
j['meshes'][0]['primitives']=j['meshes'][0]['primitives'][:1]
shutil.copyfile(source/'mirror.bin',root/'mirror.bin')
j['buffers'][0]['uri']='mirror.bin'
a=j['accessors'][0];view=j['bufferViews'][a['bufferView']];data=bytearray((root/'mirror.bin').read_bytes());uv=[]
for i in range(a['count']):
 x,y,z=struct.unpack_from('<3f',data,view.get('byteOffset',0)+a.get('byteOffset',0)+i*12);uv.extend([x+.5,z+.5])
offset=len(data);data.extend(struct.pack('<'+'f'*len(uv),*uv));(root/'mirror.bin').write_bytes(data)
j['bufferViews'].append({'buffer':0,'byteOffset':offset,'byteLength':len(uv)*4})
j['accessors'].append({'bufferView':len(j['bufferViews'])-1,'componentType':5126,'count':len(uv)//2,'type':'VEC2'})
j['meshes'][0]['primitives'][0]['attributes']['TEXCOORD_0']=len(j['accessors'])-1
j['buffers'][0]['byteLength']=len(data)
for name,factor,color,thickness in [('zero',0,[1,1,1],0),('quarter',.25,[1,1,1],0),('full',1,[1,1,1],0),('red',1,[1,0,0],0),('blue',1,[0,0,1],0),('absorbed',1,[1,1,1],.01)]:
 m=j['materials'][0];m['name']='OpaqueLookingArbitraryName'
 m['extensions']={'KHR_materials_diffuse_transmission':{'diffuseTransmissionFactor':factor,'diffuseTransmissionColorFactor':color},'KHR_materials_volume':{'thicknessFactor':thickness,'attenuationColor':[.25,.25,.25],'attenuationDistance':.01}}
 (root/(name+'.gltf')).write_text(json.dumps(j))

color=Image.new('RGBA',(16,16));factor=Image.new('RGBA',(16,16))
for y in range(16):
 for x in range(16):color.putpixel((x,y),(255,0,0,255) if y<8 else (0,0,255,255));factor.putpixel((x,y),(255,255,255,0 if x<8 else 255))
color.save(root/'transmission-color.png');factor.save(root/'transmission-factor.png')
j['materials'][0]['extensions']={'KHR_materials_diffuse_transmission':{'diffuseTransmissionFactor':1,'diffuseTransmissionColorFactor':[1,1,1],'diffuseTransmissionColorTexture':{'index':0},'diffuseTransmissionTexture':{'index':1}}}
j['images']=[{'uri':'transmission-color.png'},{'uri':'transmission-factor.png'}];j['textures']=[{'source':0},{'source':1}]
(root/'textured.gltf').write_text(json.dumps(j))
