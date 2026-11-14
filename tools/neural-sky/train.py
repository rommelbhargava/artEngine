"""Train MLDSM's 6-12-3 sky network on artEngine's single-scattering reference.
Offline only: numpy, torch. No downloaded weights or scene assets required.
"""
import argparse, json, math, time
from pathlib import Path
import numpy as np
import torch
ROOT=Path(__file__).resolve().parents[2]

def features(view, sun, turbidity):
    # Canonical sun points along -X, Z is up (paper Eq.10).
    return np.column_stack((np.sqrt(turbidity),np.arccos(sun[:,2]),view,np.linalg.norm(view-sun,axis=1))).astype('float32')

def sphere(p,ray,radius):
    b=np.sum(p*ray,axis=1); length=np.linalg.norm(p,axis=1)
    d=b*b-(length-radius)*(length+radius)
    d=np.sqrt(np.maximum(d,0))
    return -b-d,-b+d

def reference(view,sun,turbidity):
    """Linear RGB, unit sun intensity, 100m altitude. Matches sky.slang, no disk."""
    origin=np.tile([0.,0.,6360.1],(len(view),1))
    _,end=sphere(origin,view,6440)
    ds=end/16; optical=np.zeros((len(view),2));source=np.zeros_like(view)
    betaR=np.array([.0058,.0135,.0331]);betaM=.021*turbidity[:,None]/2
    mu=np.sum(view*sun,axis=1);g=.76
    phaseR=3*(1+mu*mu)/(16*np.pi)
    phaseM=(1-g*g)/(4*np.pi*np.maximum(1+g*g-2*g*mu,1e-4)**1.5)
    for i in range(16):
        p=origin+view*((i+.5)*ds[:,None]);h=np.maximum(np.linalg.norm(p,axis=1)-6360,0)
        density=np.exp(-h[:,None]/np.array([8,1.2]));tau=optical+density*ds[:,None]*.5
        _,ld=sphere(p,sun,6440);sunopt=np.zeros_like(optical)
        for j in range(6):
            lp=p+sun*((j+.5)*ld[:,None]/6);lh=np.maximum(np.linalg.norm(lp,axis=1)-6360,0)
            sunopt+=np.exp(-lh[:,None]/[8,1.2])*ld[:,None]/6
        transmission=np.exp(-betaR*(tau[:,0:1]+sunopt[:,0:1])-betaM*1.1*(tau[:,1:2]+sunopt[:,1:2]))
        source+=transmission*(betaR*density[:,0:1]*phaseR[:,None]+betaM*density[:,1:2]*phaseM[:,None])*ds[:,None]
        optical+=density*ds[:,None]
    return (20*source).astype('float32')

def sample(n,seed):
    rng=np.random.default_rng(seed);zenith=rng.uniform(0,np.pi/2,n);phi=rng.uniform(-np.pi,np.pi,n)
    z=rng.uniform(0,1,n);r=np.sqrt(1-z*z)
    view=np.column_stack((r*np.cos(phi),r*np.sin(phi),z))
    sun=np.column_stack((-np.sin(zenith),np.zeros(n),np.cos(zenith)))
    # Extra near-sun samples constrain the high-frequency circumsolar region.
    k=n//4;view[:k]=sun[:k]+rng.normal(0,.12,(k,3));view[:k,2]=np.abs(view[:k,2]);view[:k]/=np.linalg.norm(view[:k],axis=1)[:,None]
    t=rng.uniform(1,6,n)
    return features(view,sun,t), reference(view,sun,t)

class Model(torch.nn.Module):
    def __init__(self):
        super().__init__();self.hidden=torch.nn.Linear(6,12);self.output=torch.nn.Linear(12,3)
    def logits(self,x):return self.output(1/(1+self.hidden(x).square()))
    def forward(self,x):return 1/(1+self.logits(x).square())
    def radiance(self,x):return .5*self.logits(x).square() # Eq.7 composed with Eq.6; exact.

def evaluate(model,x,y):
    with torch.no_grad():p=model.radiance(torch.from_numpy(x)).numpy()
    d=p-y
    # Exposure=1 display-space error in linear tone-mapped values, not raw HDR outliers.
    return dict(linear_nrmse=float(np.sqrt(np.mean(d*d))/np.sqrt(np.mean(y*y))),tone_rmse=float(np.sqrt(np.mean((np.exp(-p)-np.exp(-y))**2))),max_radiance=float(p.max()),finite=bool(np.isfinite(p).all()))

def main():
    parser=argparse.ArgumentParser();parser.add_argument('--steps',type=int,default=3000);args=parser.parse_args()
    torch.set_num_threads(4);torch.manual_seed(17)
    x,y=sample(24000,1709);vx,vy=sample(10000,54018)
    model=Model();tx=torch.from_numpy(x);target=torch.from_numpy(1/(1+2*y))
    opt=torch.optim.Adam(model.parameters(),lr=.015)
    start=time.time()
    for step in range(args.steps):
        opt.zero_grad();loss=(model(tx)-target).square().mean();loss.backward();opt.step()
        if step%500==0:print(step,float(loss.detach()),evaluate(model,vx,vy),flush=True)
    opt=torch.optim.LBFGS(model.parameters(),lr=.8,max_iter=3000,line_search_fn='strong_wolfe',tolerance_grad=1e-9,tolerance_change=1e-12)
    def closure():
        opt.zero_grad();loss=(model(tx)-target).square().mean()+.02*(torch.log1p(model.radiance(tx))-torch.log1p(torch.from_numpy(y))).square().mean();loss.backward();return loss
    opt.step(closure)
    metrics=evaluate(model,vx,vy);print('Validation',metrics,'seconds',time.time()-start,flush=True)
    assert metrics['finite'] and metrics['tone_rmse']<.015 and metrics['linear_nrmse']<.12,metrics
    out=ROOT/'assets/neural-sky';out.mkdir(parents=True,exist_ok=True)
    data=dict(format='artEngine-MLDSM-1',architecture=[6,12,3],activation='1/(1+x*x)',radiance_decode='0.5*(1/output-1)',reference='artEngine single scattering, 16 view / 6 light steps, no solar disk',domain=dict(turbidity=[1,6],sun_zenith=[0,math.pi/2],altitude_meters=100,rayleigh=1,mie='turbidity/2'),training=dict(seed=17,samples=24000,validation_seed=54018,validation_samples=10000,optimizer='Adam + LBFGS (differs from paper SGD)',loss='scaled RGB MSE; LBFGS adds 0.02 log1p radiance MSE'),validation=metrics,weights={k:v.detach().numpy().tolist() for k,v in model.state_dict().items()})
    (out/'model.json').write_text(json.dumps(data,indent=2)+'\n',encoding='utf-8')
    def nums(a):return ','.join(format(float(v),'.9g') for v in np.array(a).flat)
    w=data['weights'];lines=['// Generated by tools/neural-sky/train.py. MLDSM 6-12-3; see assets/neural-sky/model.json.']
    for name,key,count in [('SkyHiddenWeights','hidden.weight',72),('SkyHiddenBias','hidden.bias',12),('SkyOutputWeights','output.weight',36),('SkyOutputBias','output.bias',3)]:lines.append(f'static const float {name}[{count}] = {{'+nums(w[key])+'};')
    (ROOT/'integrations/qhwi/shaders/neural_sky_weights.slang').write_text('\n'.join(lines)+'\n',encoding='utf-8')
if __name__=='__main__':main()
