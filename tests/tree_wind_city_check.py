"""Opt-in Downtown West wind stress test; never edits the source scene/settings."""
import argparse,json,os,re,subprocess
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('--scene',default=r'D:\git\thirdlife\gltf\downtownwest_complete\parts');p.add_argument('--settings');p.add_argument('--viewer');p.add_argument('--duration',type=int,default=20000);args=p.parse_args()
root=Path(__file__).resolve().parents[1];scene=Path(args.scene);assert scene.is_dir(),scene
viewer=Path(args.viewer) if args.viewer else root/'out/build/windows-gltf-qhwi/apps/viewer/Release/art_viewer.exe'
out=root/'out/captures/tree-wind-city';out.mkdir(parents=True,exist_ok=True)
settings=json.loads(Path(args.settings).read_text(encoding='utf-8-sig')) if args.settings else {}
settings.update(version=1,scene=str(scene),wind=dict(enabled=True,paused=False,strength=.04,speed=1,direction=0))
settings['camera']=dict(position=[-.09681662,-.00438258,-.13975625],yaw=-22.0758152,pitch=.28004968)
settings.setdefault('ray_tracing',{}).update(shadows=True,reflections=True,volume_shadows=True,reflection_samples=1,volume_stride=5)
settings.setdefault('fog',dict(enabled=True,ambient=0,sun_gain=1.263,anisotropy=.042,steps=59,shadow_softness=4.5,sun_shadows=True,boxes=[dict(enabled=True,position=[-.08636,-.00078,-.13704],size=[.0251,.0152,.0119],density=154,color=[.65,.75,.85])]))
settings.setdefault('sun',dict(azimuth=-47.5,elevation=42.4,intensity=7.297,shadows=True))
file=out/'test-settings.json';file.write_text(json.dumps(settings))
env={k:v for k,v in os.environ.items() if not k.startswith('ART_')}
if os.environ.get('ART_WIND_AS_REBUILD'):env['ART_WIND_AS_REBUILD']='1'
env.update(ART_SCENE_PATH=str(scene),ART_SETTINGS_FILE=str(file),ART_MATERIAL_OVERRIDES=str(root/'config/materials/downtownwest.materials.gltf'),ART_VIEWER_WIDTH='640',ART_VIEWER_HEIGHT='360',ART_VIEWER_DURATION_MS=str(args.duration),ART_VIEWER_SPIN_TEST='1',ART_VIEWER_LOCK_VIEWPORT='1',ART_VIEWER_HIDE_UI='1',ART_GPU_DEBUG='1',ART_VSYNC='0',ART_VIEWER_CAPTURE=str(out/'spin.ppm'))
log=out/'spin.log'
with log.open('w') as output:subprocess.run([str(viewer)],cwd=root,env=env,stdout=output,stderr=subprocess.STDOUT,check=True)
text=log.read_text();assert not any(s in text for s in ('D3D12 ERROR','D3D12 WARNING','CORRUPTION','Live ID3D12')),log
assert 'Ray lighting: ready=1, shadows=1, reflections=1, volume=1' in text
count=re.search(r'Tree wind dispatches: (\d+)',text);assert count and int(count[1])>10
pose=re.search(r'Final camera: ([^ ]+)',text);assert pose and float(pose[1].split(',')[3])-settings['camera']['yaw']>6.283
print('\n'.join(line for line in text.splitlines() if any(k in line for k in ('Tree wind','Ray lighting:','Final camera','Frame throughput','GPU task average'))))
print('Downtown West wind rotation: clean GPU validation; artifacts:',out)
