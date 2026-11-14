"""Real viewer A/B captures against the atmosphere teacher; no source assets."""
import os,json,subprocess,re
from pathlib import Path
from PIL import Image
import numpy as np
from make_rt_fixture import main as fixture
root=Path(__file__).resolve().parents[1];out=root/'out/captures/neural-sky';out.mkdir(parents=True,exist_ok=True)
scene=root/'out/tests/neural-sky-scene';fixture(scene,matte=True)
viewer=root/'out/build/windows-gltf-qhwi/apps/viewer/Release/art_viewer.exe'
results=[]
for elevation in (5,35,85):
    for model in (0,1):
        tag=f'viewer-{elevation}-{model}'
        env={k:v for k,v in os.environ.items() if not k.startswith('ART_')}
        env.update(ART_SCENE_PATH=str(scene),ART_SCENE_SETTINGS='0',ART_VIEWER_CAMERA='0,0,0.4,0,55',ART_VIEWER_WIDTH='960',ART_VIEWER_HEIGHT='540',ART_VIEWER_DURATION_MS='1800',ART_VIEWER_HIDE_UI='1',ART_VIEWER_LOCK_CAMERA='1',ART_VIEWER_LOCK_VIEWPORT='1',ART_GPU_DEBUG='1',ART_VSYNC='0',ART_DEPTH_PREPASS='1',ART_AO='off',ART_SKY='1',ART_SKY_MODEL=str(model),ART_SKY_TURBIDITY='2',ART_SKY_TIME='0',ART_CLOUDS='0',ART_FOG='0',ART_SHADOWS='0',ART_RT_SHADOWS='0',ART_RT_REFLECTIONS='0',ART_RT_VOLUME_SHADOWS='0',ART_TREE_WIND='0',ART_SUN_ELEVATION=str(elevation),ART_SUN_AZIMUTH='0',ART_SUN_INTENSITY='1',ART_VIEWER_CAPTURE=str(out/(tag+'.ppm')))
        log=out/(tag+'.log')
        with log.open('w') as f:subprocess.run([str(viewer)],cwd=root,env=env,stdout=f,stderr=subprocess.STDOUT,check=True)
        text=log.read_text();assert not any(s in text for s in ('D3D12 ERROR','D3D12 WARNING','CORRUPTION','Live ID3D12')),log
        image=Image.open(out/(tag+'.ppm'));assert image.size==(960,540);image.save(out/(tag+'.png'))
        metric=re.search(r'GPU task average: fog_sky_ui=([^m]+)ms',text);assert metric,text
        results.append(dict(elevation=elevation,model=model,fog_sky_ms=float(metric[1])))
    a=np.asarray(Image.open(out/f'viewer-{elevation}-0.ppm'),dtype=float)/255;b=np.asarray(Image.open(out/f'viewer-{elevation}-1.ppm'),dtype=float)/255
    error=float(np.sqrt(np.mean((a-b)**2)));assert 0.0001<error<.065,(elevation,error)
    results[-1]['srgb_rmse']=error
print(json.dumps(results,indent=2));(out/'viewer-comparison.json').write_text(json.dumps(results,indent=2))
