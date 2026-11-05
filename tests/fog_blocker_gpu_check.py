"""GPU fog orientation test against independent ray/box intersection geometry."""
import json, math, os, pathlib, struct, subprocess, sys
from PIL import Image
root=pathlib.Path(__file__).resolve().parents[1]
folder=root/'out/tests/fog-blocker'; folder.mkdir(parents=True,exist_ok=True)
positions=[];normals=[];indices=[]
def box(lo,hi):
 for axis in range(3):
  u,v=(axis+1)%3,(axis+2)%3
  for side in (0,1):
   start=len(positions)//3;n=[0,0,0];n[axis]=side*2-1
   for a,b in ((0,0),(1,0),(1,1),(0,1)):
    p=list(lo);p[axis]=hi[axis] if side else lo[axis];p[u]=hi[u] if a else lo[u];p[v]=hi[v] if b else lo[v];positions.extend(p);normals.extend(n)
   indices.extend(start+i for i in ((0,1,2,0,2,3) if side else (0,2,1,0,3,2)))
box((-.05,.20,-.30),(.05,.21,.30))
# Bounds anchors keep import normalization centered with unit extent.
for x in (-.5,.49):
 for y in (-.5,.49):
  for z in (-.5,.49):box((x,y,z),(x+.01,y+.01,z+.01))
payload=bytearray();views=[]
for data,fmt in ((positions,'f'),(normals,'f'),(indices,'I')):
 block=struct.pack('<'+fmt*len(data),*data);views.append(dict(buffer=0,byteOffset=len(payload),byteLength=len(block)));payload+=block
scene=dict(asset=dict(version='2.0'),scene=0,scenes=[dict(nodes=[0])],nodes=[dict(mesh=0)],buffers=[dict(uri='blocker.bin',byteLength=len(payload))],bufferViews=views,accessors=[dict(bufferView=0,componentType=5126,count=len(positions)//3,type='VEC3',min=[-.5]*3,max=[.5]*3),dict(bufferView=1,componentType=5126,count=len(normals)//3,type='VEC3'),dict(bufferView=2,componentType=5125,count=len(indices),type='SCALAR')],materials=[dict(doubleSided=True,pbrMetallicRoughness=dict(baseColorFactor=[.5,.5,.5,1],metallicFactor=0,roughnessFactor=1))],meshes=[dict(primitives=[dict(attributes=dict(POSITION=0,NORMAL=1),indices=2,material=0)])])
(folder/'blocker.bin').write_bytes(payload);(folder/'blocker.gltf').write_text(json.dumps(scene))
viewer=pathlib.Path(sys.argv[1]) if len(sys.argv)>1 else root/'out/build/windows-gltf-qhwi/apps/viewer/Release/art_viewer.exe'
for yaw in (0,15,-15):
 for az in (-90,0,90):
  tag=f'{yaw}_{az}'; settings=folder/f'{tag}.json';capture=folder/f'{tag}.ppm';log=folder/f'{tag}.log'
  settings.write_text(json.dumps(dict(version=1,scene=str(folder/'blocker.gltf'),camera=dict(position=[0,0,.4],yaw=math.radians(yaw),pitch=0),fog=dict(enabled=True,debug_view=1,ambient=0,sun_gain=1,anisotropy=0,steps=64,shadow_softness=0,sun_shadows=True,boxes=[dict(enabled=True,position=[0,0,0],size=[.5,.2,.0001],density=10000,color=[1,1,1])]),sky=dict(enabled=False),sun=dict(azimuth=az,elevation=55,intensity=1,shadows=True),ray_tracing=dict(volume_shadows=True,shadows=True,reflections=True,volume_stride=1,bias=.000001,distance=2))))
  env={k:v for k,v in os.environ.items() if not k.startswith('ART_')};env.update(ART_SCENE_PATH=str(folder/'blocker.gltf'),ART_SETTINGS_FILE=str(settings),ART_VIEWER_WIDTH='640',ART_VIEWER_HEIGHT='360',ART_VIEWER_DURATION_MS='500',ART_VIEWER_LOCK_CAMERA='1',ART_VIEWER_LOCK_VIEWPORT='1',ART_VIEWER_HIDE_UI='1',ART_GPU_DEBUG='1',ART_VIEWER_CAPTURE=str(capture),ART_RT_SHADOWS='1',ART_RT_REFLECTIONS='1',ART_RT_VOLUME_SHADOWS='1',ART_SKY='0',ART_AO='off',ART_VSYNC='0')
  with log.open('w') as output:subprocess.run([str(viewer)],cwd=root,env=env,stdout=output,stderr=subprocess.STDOUT,check=True)
  text=log.read_text();assert not any(t in text for t in ['D3D12 ERROR','D3D12 WARNING','CORRUPTION']),log
  assert 'Ray lighting: ready=1, shadows=1, reflections=1, volume=1' in text,log
  image=Image.open(capture).convert('RGB');w,h=image.size;assert (w,h)==(640,360)
  a=math.radians(yaw);sun=(math.cos(math.radians(55))*math.sin(math.radians(az)),math.sin(math.radians(55)),math.cos(math.radians(55))*math.cos(math.radians(az)))
  errors=total=dark=lit=0
  for py in range(h):
   for px in range(w):
    vx=(2*(px+.5)/w-1)*.75*w/h;vy=-(2*(py+.5)/h-1)*.75
    d=(math.cos(a)*vx+math.sin(a),vy,math.sin(a)*vx-math.cos(a))
    if d[2]>=0:continue
    t=-.4/d[2];p=(d[0]*t,d[1]*t,0)
    if abs(p[0])>.24 or abs(p[1])>.09:continue
    travel=(.205-p[1])/sun[1];qx=p[0]+travel*sun[0];qz=travel*sun[2]
    # Exclude the finite-thickness block's silhouette boundary.
    if abs(abs(qx)-.05)<.015 or abs(abs(qz)-.30)<.015:continue
    expected=abs(qx)<.05 and abs(qz)<.30
    actual=image.getpixel((px,py))[0]<3
    errors+=actual!=expected;total+=1;dark+=expected;lit+=not expected
  assert dark>100 and lit>100,(tag,dark,lit)
  print(tag,'shadow disagreement',errors,'/',total,flush=True)
  assert errors/total<.01,(tag,errors,total)
print('GPU fog ray direction and camera reconstruction match analytic blocker shadows.')
