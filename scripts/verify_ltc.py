"""Real QHWI LTC captures and clustered/baseline comparisons; stdlib only."""
import os,re,subprocess,sys,math
from pathlib import Path
root=Path(__file__).resolve().parents[1];config=sys.argv[1] if len(sys.argv)>1 else 'Release'
exe=root/'out/build/windows-gltf-qhwi/apps/viewer'/config/'art_local_lighting_gpu_check.exe'
out=root/'out/captures'/('ltc-'+config);out.mkdir(parents=True,exist_ok=True)
env={k:v for k,v in os.environ.items() if not k.startswith('ART_')}
env.update(ART_GPU_DEBUG='1',ART_VIEWER_HIDE_UI='1',ART_LIGHT_FIXTURE_MODE='off',ART_VIEWER_WIDTH='1280',ART_VIEWER_HEIGHT='720',ART_VIEWER_DURATION_MS='500',ART_VIEWER_CAMERA='0,0,2,0,0',ART_VIEWER_LOCK_CAMERA='1',ART_VIEWER_LOCK_VIEWPORT='1',ART_SHADOWS='0',ART_SUN_INTENSITY='0',ART_AMBIENT='0',ART_IBL='0',ART_GRAPH_EXECUTOR='1')
def code(x):
    x=x/(1+x);return round(255*(12.92*x if x<=.0031308 else 1.055*x**(1/2.4)-.055))
def run(name,mode,rough,metal,nv,cluster,enabled=1,master=1):
    e=env.copy();e.update(ART_LTC_FIXTURE=mode,ART_LTC_ROUGHNESS=str(rough),ART_LTC_METALLIC=str(metal),ART_LTC_NOV=str(nv),ART_CLUSTERED_LIGHTING=str(cluster),ART_AREA_LIGHTS=str(enabled),ART_LOCAL_LIGHTS=str(master),ART_VIEWER_CAPTURE=str(out/(name+'.ppm')))
    r=subprocess.run([str(exe)],env=e,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,timeout=90);log=r.stdout.decode('utf-8',errors='replace');(out/(name+'.log')).write_text(log)
    assert r.returncode==0,(name,r.returncode,log)
    assert not re.search(r'Graphics\[(Warning|Error)\]',log),(name,log)
    assert 'LTC lookup: 4096 records' in log
    assert re.search(r'Shared graph executor: [1-9][0-9]* recorded frames',log)
    assert 'Shared lighting memory released: live=0, pending=0, native handles=0' in log
    h=(out/(name+'.ppm')).read_bytes().split(b'\n',3);w,height=map(int,h[1].split());pixels=h[3];assert w>=320 and height>=240 and len(pixels)==w*height*3
    i=((height//2)*w+w//2)*3;actual=tuple(pixels[i:i+3]);reference=tuple(code(float(v)) for v in re.search(r'LTC expected linear: ([^\r\n]+)',log).group(1).split(',')) if enabled and master else (0,0,0)
    assert max(abs(a-b) for a,b in zip(actual,reference))<=3,(name,actual,reference)
    print(name,actual,'reference',reference,flush=True);return h,pixels
cases=[('normal',.045,0,1),('normal',.1,1,1),('normal',.3,1,.5),('normal',.7,1,.01),('normal',1,0,.1),('normal',1,1,.1),('horizon',.5,0,1),('near',.5,1,1),('backside',.5,0,1),('range',.5,0,1),('overflow',.5,0,1)]
for k,(mode,rough,metal,nv) in enumerate(cases):
    a=run(str(k)+'-baseline',mode,rough,metal,nv,0);b=run(str(k)+'-clustered',mode,rough,metal,nv,1)
    assert a==b,('Clustered LTC output differs',k)
run('disabled','normal',.5,0,1,1,0)
run('master-disabled','normal',.5,0,1,1,1,0)
print('LTC PASS: 24 captures; reference, roughness/view extremes, clipped horizon, near plane, sidedness, range, disable and cluster overflow.')
