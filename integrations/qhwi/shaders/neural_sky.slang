#include "neural_sky_weights.slang"
// Satilmis et al., A Machine-Learning-Driven Sky Model, Eq.6/7/10.
// Engine Y-up -> paper Z-up. Canonical sun azimuth is pi (-X).
float3 NeuralSkyDiffuse(float3 ray,float3 sun,float turbidity) {
    float horizontal=length(sun.xz);
    float2 sunXZ=horizontal>1e-6?sun.xz/horizontal:float2(-1,0);
    float vx=-dot(ray.xz,sunXZ);
    float vy=ray.x*sunXZ.y-ray.z*sunXZ.x;
    float inputs[6]={sqrt(clamp(turbidity,1,6)),acos(clamp(sun.y,0,1)),vx,vy,ray.y,length(ray-sun)};
    float hidden[12];
    [unroll] for(uint h=0;h<12;++h) {
        float v=SkyHiddenBias[h];
        [unroll] for(uint i=0;i<6;++i)v+=SkyHiddenWeights[h*6+i]*inputs[i];
        hidden[h]=1/(1+v*v);
    }
    float3 result=0;
    [unroll] for(uint o=0;o<3;++o) {
        float v=SkyOutputBias[o];
        [unroll] for(uint h=0;h<12;++h)v+=SkyOutputWeights[o*12+h]*hidden[h];
        // 0.5*(1/(1/(1+v*v))-1) simplifies exactly, avoiding cancellation.
        result[o]=.5*v*v;
    }
    return result;
}
float3 NeuralSkyRadiance(float3 ray,float3 sun,float turbidity) {
    float3 color=NeuralSkyDiffuse(ray,sun,turbidity);
    float disk=smoothstep(cos(.0055),cos(.0043),dot(ray,sun));
    if(disk>0) {
        // Solar disk is not learned. Integrate its atmospheric extinction at
        // the model's fixed observer altitude, matching the training reference.
        float3 origin=float3(0,6360.1,0);
        float distance=SkySphere(origin,ray,6440).y;float2 optical=0;
        for(uint i=0;i<16;++i) {
            float height=max(length(origin+ray*((float(i)+.5)*distance/16))-6360,0);
            optical+=exp(-height/float2(8,1.2))*distance/16;
        }
        color+=exp(-float3(.0058,.0135,.0331)*optical.x-.021*turbidity*.5*1.1*optical.y)*disk*20;
    }
    return color;
}
