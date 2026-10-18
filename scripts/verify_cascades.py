"""Real QHWI shadow atlas/culling/cache and alpha-cutout regression captures."""
import os,re,struct,subprocess,sys,zlib
from pathlib import Path
root=Path(__file__).resolve().parents[1];config=sys.argv[1] if len(sys.argv)>1 else 'Release'
exe=root/'out/build/windows-gltf-qhwi/apps/viewer'/config/'art_local_lighting_gpu_check.exe'
out=root/'out/captures'/('cascades-'+config);out.mkdir(parents=True,exist_ok=True)
env={k:v for k,v in os.environ.items() if not k.startswith('ART_')}
env.update(ART_GPU_DEBUG='1',ART_VIEWER_HIDE_UI='1',ART_LIGHT_FIXTURE_MODE='off',ART_CASCADE_FIXTURE='1',ART_IBL='0',ART_LOCAL_LIGHTS='0',ART_VIEWER_WIDTH='1920',ART_VIEWER_HEIGHT='1080',ART_VIEWER_DURATION_MS='700',ART_VIEWER_CAMERA='0,.65,1.4,0,-25',ART_VIEWER_LOCK_CAMERA='1',ART_VIEWER_LOCK_VIEWPORT='1',ART_SHADOW_DISTANCE='4',ART_SUN_AZIMUTH='-90',ART_SUN_ELEVATION='15',ART_SHADOWS='1',ART_GRAPH_EXECUTOR='1',ART_CLUSTERED_LIGHTING='1')
def mask(name,half):
    p=out/(name+'.png');rgba=bytearray()
    for y in range(4):
        rgba.append(0)
        for x in range(4):rgba.extend([255,255,255,255 if half and x>=2 else 0])
    def chunk(t,b):return struct.pack('>I',len(b))+t+b+struct.pack('>I',zlib.crc32(t+b)&0xffffffff)
    p.write_bytes(b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',4,4,8,6,0,0,0))+chunk(b'IDAT',zlib.compress(rgba))+chunk(b'IEND',b''));return p

def run(name,**settings):
    e=env.copy();e.update({k:str(v) for k,v in settings.items()});e['ART_VIEWER_CAPTURE']=str(out/(name+'.ppm'))
    r=subprocess.run([str(exe)],env=e,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,timeout=90)
    log=r.stdout.decode('utf-8',errors='replace');(out/(name+'.log')).write_text(log)
    assert r.returncode==0,(name,log)
    assert not re.search(r'Graphics\[(Warning|Error)\]',log),(name,log)
    assert re.search(r'Shared graph executor: [1-9][0-9]* recorded frames',log)
    assert 'Shared lighting memory released: live=0, pending=0, native handles=0' in log
    stats=re.search(r'Cascade atlas: 4x2048, updates=(\d+), cache hits=(\d+), caster selections=(\d+)/(\d+)',log);assert stats,(name,log)
    u,h,s,p=map(int,stats.groups());print(name,'updates/hits/selected/potential',u,h,s,p,flush=True)
    if settings.get('ART_SHADOW_CACHE')==1 and not settings.get('ART_CASCADE_SELF_TEST'):assert u==1 and h>0
    if settings.get('ART_SHADOW_CULLING')==1 and settings.get('ART_SHADOWS',1)!=0:assert s<p
    data=(out/(name+'.ppm')).read_bytes().split(b'\n',3);w,height=map(int,data[1].split());pixels=data[3]
    assert w>=320 and height>=240 and len(pixels)==w*height*3
    scene=pixels
    return scene,log
base,_=run('unculled-uncached',ART_SHADOW_CULLING=0,ART_SHADOW_CACHE=0)
culled,log=run('culled-uncached',ART_SHADOW_CULLING=1,ART_SHADOW_CACHE=0)
assert base==culled,'Caster culling changed scene pixels'
cached,_=run('culled-cached',ART_SHADOW_CULLING=1,ART_SHADOW_CACHE=1)
assert cached==base,'Cached atlas changed scene pixels'
cutout,_=run('cutout',ART_SHADOW_CULLING=1,ART_SHADOW_CACHE=1,ART_CASCADE_MASK=mask('half-mask',True))
clear,_=run('transparent',ART_SHADOW_CULLING=1,ART_SHADOW_CACHE=1,ART_CASCADE_MASK=mask('clear-mask',False))
off,_=run('disabled',ART_SHADOW_CULLING=1,ART_SHADOW_CACHE=0,ART_SHADOWS=0)
assert clear==off,'Transparent caster still casts a shadow'
assert sum(base)<sum(cutout)<sum(clear),'Alpha cutout does not preserve partial shadow coverage'
assert sum(a!=b for a,b in zip(base,clear))>300,'Offscreen caster produced no visible shadow'
_,moving=run('invalidation',ART_SHADOW_CULLING=1,ART_SHADOW_CACHE=1,ART_CASCADE_SELF_TEST=1,ART_VIEWER_DURATION_MS=0)
assert 'moving revision=2, caster-only invalidations=1' in moving,moving
print('CSM PASS: culling/cache equality, offscreen caster retention, alpha-cutout/transparent shadows, GPU validation.')
