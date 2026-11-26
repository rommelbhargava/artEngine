"""Real-device wind integration checks; generated assets only."""
import json, os, subprocess, sys
from pathlib import Path
from PIL import Image, ImageChops, ImageStat
from make_rt_fixture import main as make_fixture
root=Path(__file__).resolve().parents[1]
viewer=Path(sys.argv[1]) if len(sys.argv)>1 else root/'out/build/windows-gltf-qhwi/apps/viewer/Release/art_viewer.exe'
out=root/'out/captures/tree-wind';out.mkdir(parents=True,exist_ok=True)
for kind in ('reflection','shadow','raster'):
    matte=kind!='reflection'
    folder=root/'out/tests'/('wind-'+kind);make_fixture(folder,matte=matte)
    file=folder/'mirror.gltf';scene=json.loads(file.read_text());primitives=scene['meshes'][0]['primitives']
    scene['meshes']=[dict(name='SM_lamps_tree_light',primitives=[primitives[0]]),dict(name='sm_tree_oak_a',primitives=[primitives[1]])]
    scene['nodes']=[dict(mesh=0),dict(mesh=1)];scene['scenes'][0]['nodes']=[0,1];file.write_text(json.dumps(scene))
    for time in (0,3):
        tag=kind+str(time)
        env={k:v for k,v in os.environ.items() if not k.startswith('ART_')}
        if os.environ.get('ART_WIND_AS_REBUILD'):env['ART_WIND_AS_REBUILD']='1'
        env.update(ART_SCENE_PATH=str(folder),ART_SCENE_SETTINGS='0',ART_VIEWER_CAMERA='0,0.04,0.4,0,-12',ART_VIEWER_WIDTH='640',ART_VIEWER_HEIGHT='360',ART_VIEWER_DURATION_MS='600',ART_VIEWER_HIDE_UI='1',ART_VIEWER_LOCK_CAMERA='1',ART_VIEWER_LOCK_VIEWPORT='1',ART_GPU_DEBUG='1',ART_VSYNC='0',ART_DEPTH_PREPASS='1',ART_AO='off',ART_SKY='0',ART_FOG='0',ART_SHADOWS='1',ART_RT_SHADOWS='0' if kind=='raster' else '1',ART_RT_REFLECTIONS='0' if matte else '1',ART_RT_VOLUME_SHADOWS='0',ART_RT_REFLECTION_SAMPLES='1',ART_RT_DISTANCE='2',ART_TREE_WIND='1',ART_WIND_STRENGTH='.08',ART_WIND_TIME=str(time),ART_VIEWER_CAPTURE=str(out/(tag+'.ppm')))
        log=out/(tag+'.log')
        with log.open('w') as f:subprocess.run([str(viewer)],cwd=root,env=env,stdout=f,stderr=subprocess.STDOUT,check=True)
        text=log.read_text();assert 'Tree wind: 24 unique vertices' in text,log
        assert 'Tree wind dispatches: 1;' in text,log
        if kind!='raster': assert 'Ray tracing: Hardware rays active' in text,log
        assert not any(s in text for s in ('D3D12 ERROR','D3D12 WARNING','CORRUPTION','Live ID3D12')),log
    a=Image.open(out/(kind+'0.ppm')).convert('RGB')
    b=Image.open(out/(kind+'3.ppm')).convert('RGB');assert a.size==b.size==(640,360)
    # Lower floor is below the direct box. A change here must come from the
    # moving ray shadow/reflection, not the visible box's silhouette.
    delta=ImageChops.difference(a,b).crop((0,240,640,360))
    changed=sum(max(p)>8 for p in delta.getdata())
    if matte:
        # Neutral floor pixels in both images; exclude the red moving box and black sky.
        changed=sum(max(abs(x-y) for x,y in zip(p,q))>8 and p[0]<=p[1]*1.1 and q[0]<=q[1]*1.1 and min(p)>10 and min(q)>10 for p,q in zip(a.getdata(),b.getdata()))
    print(kind,'changed floor pixels:',changed,flush=True)
    assert changed>30,('Animated ray effect missing',matte,changed)
print('Tree wind GPU rendering: depth/PBR and ray shadow/reflection integration passed')
