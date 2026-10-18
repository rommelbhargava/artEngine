"""Real QHWI captures against independent constant-environment GGX quadrature.
Run after building art_local_lighting_gpu_check; no Python packages required.
"""
import math, os, re, subprocess, sys
from pathlib import Path
root=Path(__file__).resolve().parents[1]
configuration=sys.argv[1] if len(sys.argv)>1 else 'Release'
exe=root/'out/build/windows-gltf-qhwi/apps/viewer'/configuration/'art_local_lighting_gpu_check.exe'
out=root/'out/captures'/('ibl-'+configuration);out.mkdir(parents=True,exist_ok=True)
env=os.environ.copy()
for key in list(env):
    if key.startswith(('ART_MEMORY_FIXTURE','ART_ENVIRONMENT','ART_IBL','ART_VIEWER','ART_SHADOW','ART_SCENE','ART_LOCAL','ART_CLUSTER','ART_GRAPH','ART_GPU','ART_LIGHT_FIXTURE','ART_SUN','ART_AMBIENT','ART_CASCADE')):env.pop(key)
env.update(ART_GPU_DEBUG='1',ART_VIEWER_HIDE_UI='1',ART_LIGHT_FIXTURE_MODE='off',ART_VIEWER_WIDTH='1920',ART_VIEWER_HEIGHT='1080',ART_VIEWER_DURATION_MS='700',ART_VIEWER_CAMERA='0,0,2,0,0',ART_VIEWER_LOCK_CAMERA='1',ART_VIEWER_LOCK_VIEWPORT='1',ART_SHADOWS='0',ART_SUN_INTENSITY='0',ART_AMBIENT='0',ART_IBL='1',ART_GRAPH_EXECUTOR='1',ART_CLUSTERED_LIGHTING='1')
def capture(name,**settings):
    e=env.copy();e.update({k:str(v) for k,v in settings.items()});e['ART_VIEWER_CAPTURE']=str(out/(name+'.ppm'))
    result=subprocess.run([str(exe)],env=e,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,timeout=90)
    log=result.stdout.decode('utf-8',errors='replace');(out/(name+'.log')).write_text(log)
    assert result.returncode==0,(name,result.returncode,log)
    assert not re.search(r'Graphics\[(Warning|Error)\]',log),(name,log)
    assert re.search(r'Shared graph executor: [1-9][0-9]* recorded frames',log),(name,log)
    assert 'Shared lighting memory released: live=0, pending=0, native handles=0' in log
    data=(out/(name+'.ppm')).read_bytes();header=data.split(b'\n',3);assert header[0]==b'P6';w,h=map(int,header[1].split());pixels=header[3];offset=((h//2)*w+w//2)*3
    color=tuple(pixels[offset:offset+3]);print(name,color,flush=True);return color

def encode(x):
    x=x/(1+x);return round(255*(12.92*x if x<=.0031308 else 1.055*x**(1/2.4)-.055))
# At N=V the independent hemisphere integral reduces to a 1D theta quadrature.
def expected(rough,metal,gain=1):
    rough=max(.045,rough);a2=rough**4;A=B=0;steps=16384
    for i in range(steps):
        t=(i+.5)*math.pi/(2*steps);nl=math.cos(t);nh=math.cos(t/2);vh=nh
        d=a2/(math.pi*(nh*nh*(a2-1)+1)**2)
        vis=.5/(nl+math.sqrt(nl*nl*(1-a2)+a2))
        weight=d*vis*nl*math.sin(t)*math.pi**2/steps;fc=(1-vh)**5;A+=weight*(1-fc);B+=weight*fc
    result=[]
    for base in (.5,.2,.1):
        f0=.04*(1-metal)+base*metal
        diffuse=base*(1-metal)*(1-f0)
        result.append(encode(gain*(diffuse+f0*A+B)))
    return tuple(result)
for metal in (0,1):
    for rough in (.2,.5,.9):
        actual=capture(f'm{metal}-r{rough}',ART_IBL_FIXTURE='constant',ART_IBL_METALLIC=metal,ART_IBL_ROUGHNESS=rough)
        reference=expected(rough,metal);assert max(abs(a-b) for a,b in zip(actual,reference))<=3,(actual,reference)
actual=capture('exposure-plus-one',ART_IBL_FIXTURE='constant',ART_IBL_METALLIC=0,ART_IBL_ROUGHNESS=.5,ART_ENVIRONMENT_EXPOSURE=1)
assert max(abs(a-b) for a,b in zip(actual,expected(.5,0,2)))<=3
black=capture('disabled',ART_IBL_FIXTURE='constant',ART_IBL='0');assert max(black)<=1
left=capture('rotate-minus90',ART_IBL_FIXTURE='directional',ART_IBL_METALLIC=1,ART_IBL_ROUGHNESS=.2,ART_ENVIRONMENT_ROTATION=-90)
right=capture('rotate-plus90',ART_IBL_FIXTURE='directional',ART_IBL_METALLIC=1,ART_IBL_ROUGHNESS=.2,ART_ENVIRONMENT_ROTATION=90)
assert left[0]>right[0]+30 and right[2]>left[2]+30,(left,right)
rough_left=capture('rough-rotate-minus90',ART_IBL_FIXTURE='directional',ART_IBL_METALLIC=1,ART_IBL_ROUGHNESS=.9,ART_ENVIRONMENT_ROTATION=-90)
rough_right=capture('rough-rotate-plus90',ART_IBL_FIXTURE='directional',ART_IBL_METALLIC=1,ART_IBL_ROUGHNESS=.9,ART_ENVIRONMENT_ROTATION=90)
assert abs(rough_left[0]-rough_right[0]) < abs(left[0]-right[0])*.5,(rough_left,rough_right)
# Load actual Radiance bytes end-to-end, radiance 4: HDR must survive upload.
hdr=out/'constant4.hdr';hdr.write_bytes(b'#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n\n-Y 2 +X 8\n'+bytes([2,2,0,8,136,128,136,128,136,128,136,131])*2)
actual=capture('loaded-hdr4',ART_IBL_FIXTURE='constant',ART_ENVIRONMENT_PATH=hdr,ART_IBL_METALLIC=0,ART_IBL_ROUGHNESS=.5)
assert max(abs(a-b) for a,b in zip(actual,expected(.5,0,4)))<=3
print('IBL PASS: dielectric/metal roughness, HDR >1, exposure, rotation, disable, graph and GPU validation.')
