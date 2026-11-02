from pathlib import Path
import json,shutil,sys
root=Path(sys.argv[1]);output=Path(sys.argv[2]);profile=json.loads(Path(sys.argv[3]).read_text());lookup={m['name']:m for m in profile['materials']}
for label,folder,meshIndex in [('blue','orig_00098',1),('grey','orig_00107',2),('yellow','orig_00161',2)]:
 source=root/folder;p=next(source.glob('*.gltf'));j=json.loads(p.read_text());dst=output/label;dst.mkdir(parents=True,exist_ok=True)
 for file in source.iterdir():
  if file.is_file() and file.suffix.lower() in ['.bin','.png','.jpg','.jpeg']:shutil.copyfile(file,dst/file.name)
 mesh=j['meshes'][meshIndex];j['meshes']=[mesh];j['nodes']=[{'mesh':0}];j['scenes']=[{'nodes':[0]}];j['scene']=0
 for prim in mesh['primitives']:
  i=prim['material'];key=p.relative_to(root).as_posix()+'#'+str(i)
  if key not in lookup:continue
  extensions=json.loads(json.dumps(lookup[key]['extensions']));extensions['KHR_materials_diffuse_transmission']['diffuseTransmissionColorTexture']=j['materials'][i]['pbrMetallicRoughness']['baseColorTexture']
  j['materials'][i].setdefault('extensions',{}).update(extensions)
 j['extensionsUsed']=list(set(j.get('extensionsUsed',[])+['KHR_materials_diffuse_transmission','KHR_materials_volume']))
 (dst/'scene.gltf').write_text(json.dumps(j))
