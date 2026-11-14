"""Held-out reference accuracy and GPU fixtures for the shipped neural sky.
Run this, build art_neural_sky_gpu_check, then pass out/tests/neural-sky.bin.
"""
import importlib.util,json
from pathlib import Path
import numpy as np
import torch
root=Path(__file__).resolve().parents[1]
spec=importlib.util.spec_from_file_location('sky_train',root/'tools/neural-sky/train.py');train=importlib.util.module_from_spec(spec);spec.loader.exec_module(train)
torch.set_num_threads(2)
data=json.loads((root/'assets/neural-sky/model.json').read_text())
model=train.Model();model.load_state_dict({k:torch.tensor(v) for k,v in data['weights'].items()})
x,y=train.sample(20000,99102);metrics=train.evaluate(model,x,y)
assert metrics['finite'] and metrics['tone_rmse']<.015 and metrics['linear_nrmse']<.12,metrics
# Reference images at sunrise, mid-day and near zenith; disjoint from training.
from PIL import Image
out=root/'out/captures/neural-sky';out.mkdir(parents=True,exist_ok=True)
for elevation in (5,35,85):
    w,h=512,128;phi=np.tile(np.linspace(-np.pi,np.pi,w),h);z=np.repeat(np.linspace(.999,0,h),w)
    view=np.column_stack((np.sqrt(1-z*z)*np.cos(phi),np.sqrt(1-z*z)*np.sin(phi),z))
    theta=np.pi/2-np.deg2rad(elevation);sun=np.tile([-np.sin(theta),0,np.cos(theta)],(len(view),1));t=np.full(len(view),2.)
    with torch.no_grad():pred=model.radiance(torch.from_numpy(train.features(view,sun,t))).numpy()
    truth=train.reference(view,sun,t)
    def display(a):
        a=1-np.exp(-a);return np.where(a<=.0031308,12.92*a,1.055*np.maximum(a,0)**(1/2.4)-.055)
    pair=np.concatenate((display(truth).reshape(h,w,3),display(pred).reshape(h,w,3)),axis=0)
    Image.fromarray(np.uint8(np.clip(pair,0,1)*255)).save(out/f'reference-neural-{elevation}.png')
# Canonical features generate expected values, then rotate both directions in
# world space. This independently checks shader Eq.10 and Y-up/Z-up mapping.
rng=np.random.default_rng(433);n=1000;z=rng.uniform(0,1,n);phi=rng.uniform(-np.pi,np.pi,n)
v=np.column_stack((np.sqrt(1-z*z)*np.cos(phi),np.sqrt(1-z*z)*np.sin(phi),z))
theta=rng.uniform(.01,np.pi/2,n);s=np.column_stack((-np.sin(theta),np.zeros(n),np.cos(theta)));t=rng.uniform(1,6,n)
with torch.no_grad():expected=model.radiance(torch.from_numpy(train.features(v,s,t))).numpy()
rows=[]
for angle in (0,.5,np.pi/2,np.pi,2*np.pi-1e-5):
    c,ss=np.cos(angle),np.sin(angle)
    def rotate(a):return np.column_stack((a[:,0]*c-a[:,1]*ss,a[:,2],a[:,0]*ss+a[:,1]*c))
    rows.append(np.column_stack((rotate(v),t,rotate(s),np.zeros(n),expected,np.zeros(n))))
fixture=root/'out/tests/neural-sky.bin';fixture.parent.mkdir(parents=True,exist_ok=True);np.concatenate(rows).astype('float32').tofile(fixture)
(out/'accuracy.json').write_text(json.dumps(metrics,indent=2))
print('Independent held-out sky accuracy:',metrics,flush=True);print('GPU fixture:',fixture,flush=True)
