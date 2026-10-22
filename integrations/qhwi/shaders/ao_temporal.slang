#include "camera.slang"
#include "clusters.slang"
#include "ambient_occlusion.slang"
Texture2D<float> spatialAo : register(t0);
Texture2D<float4> previousHistory : register(t1);
RWTexture2D<float> finalAo : register(u0);
RWTexture2D<float4> nextHistory : register(u1);
cbuffer PreviousCamera : register(b4) {
    float4 previousPositionAspect,previousRight,previousUp,previousForward;
    float4 temporalSettings; // history valid, blend, radius, unused
}
float3 WorldVector(float3 value) {return cameraRight.xyz*value.x+cameraUp.xyz*value.y+cameraForward.xyz*value.z;}
float2 EncodeNormal(float3 n) {
    n/=abs(n.x)+abs(n.y)+abs(n.z);
    return n.z>=0?n.xy:(1-abs(n.yx))*float2(n.x>=0?1:-1,n.y>=0?1:-1);
}
float3 DecodeNormal(float2 oct) {
    float3 n=float3(oct,1-abs(oct.x)-abs(oct.y));
    const float t=saturate(-n.z);n.xy+=float2(n.x>=0?-t:t,n.y>=0?-t:t);return normalize(n);
}
[shader("compute")][numthreads(8,8,1)]
void computeMain(uint2 pixel:SV_DispatchThreadID) {
    uint w,h;finalAo.GetDimensions(w,h);if(any(pixel>=uint2(w,h)))return;
    const float2 uv=(float2(pixel)+.5)/float2(w,h);
    const float depth=AoDepth(uv),current=spatialAo.Load(int3(pixel,0));
    if(depth>=19.999||aoSettings.x<.5||aoSettings.z<=0) {
        finalAo[pixel]=1;nextHistory[pixel]=float4(1,depth,0,0);return;
    }
    const float3 p=AoReconstruct(uv,depth),viewNormal=AoNormal(uv),worldNormal=normalize(WorldVector(viewNormal));
    const float3 world=cameraPositionAndAspect.xyz+WorldVector(p);
    const float3 delta=world-previousPositionAspect.xyz;
    const float3 prev=float3(dot(delta,previousRight.xyz),dot(delta,previousUp.xyz),dot(delta,previousForward.xyz));
    float value=current;
    if(temporalSettings.x>.5&&prev.z>0) {
        const float2 previousUv=float2(prev.x/(.75*previousPositionAspect.w*prev.z),-prev.y/(.75*prev.z))*.5+.5;
        const float2 location=previousUv*float2(w,h)-.5;
        const int2 base=int2(floor(location));const float2 blend=frac(location);
        float sum=0,weights=0;
        [unroll]for(int y=0;y<2;++y)[unroll]for(int x=0;x<2;++x) {
            const int2 tap=base+int2(x,y);if(any(tap<0)||any(tap>=int2(w,h)))continue;
            const float4 history=previousHistory.Load(int3(tap,0));
            const float threshold=max(prev.z*.002,temporalSettings.z*.015);
            if(abs(history.y-prev.z)>threshold||dot(DecodeNormal(history.zw),worldNormal)<.95)continue;
            const float weight=(x!=0?blend.x:1-blend.x)*(y!=0?blend.y:1-blend.y);
            sum+=history.x*weight;weights+=weight;
        }
        if(weights>.25) {
            float minimum=current,maximum=current;
            [unroll]for(int y=-1;y<=1;++y)[unroll]for(int x=-1;x<=1;++x) {
                const int2 tap=clamp(int2(pixel)+int2(x,y),int2(0),int2(w-1,h-1));
                const float2 tapUv=(float2(tap)+.5)/float2(w,h);const float z=AoDepth(tapUv);
                if(abs(dot(viewNormal,AoReconstruct(tapUv,z)-p))>temporalSettings.z*.02)continue;
                const float sample=spatialAo.Load(int3(tap,0));minimum=min(minimum,sample);maximum=max(maximum,sample);
            }
            const float history=clamp(sum/weights,minimum-.03,maximum+.03);
            value=lerp(current,history,temporalSettings.y);
        }
    }
    value=saturate(value);finalAo[pixel]=value;nextHistory[pixel]=float4(value,depth,EncodeNormal(worldNormal));
}
