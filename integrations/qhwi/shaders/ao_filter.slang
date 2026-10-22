#include "camera.slang"
#include "clusters.slang"
#include "ambient_occlusion.slang"
Texture2D<float> rawAo : register(t0);
RWTexture2D<float> outputAo : register(u0);
[shader("compute")]
[numthreads(8,8,1)]
void computeMain(uint3 id:SV_DispatchThreadID) {
    uint w,h;outputAo.GetDimensions(w,h);if(id.x>=w||id.y>=h)return;
    const float2 texel=1.f/float2(w,h),uv=(float2(id.xy)+.5)*texel;
    const float depth=AoDepth(uv);
    if(depth>=19.999||aoSettings.x<.5||aoSettings.z<=0){outputAo[id.xy]=1;return;}
    const float3 p=AoReconstruct(uv,depth),n=AoNormal(uv);
    // Plane distance and normal agreement prevent bleeding across silhouettes
    // and intersecting surfaces while smoothing rotated sample patterns.
    float sum=rawAo.Load(int3(id.xy,0)),weight=1;
    [loop]for(int y=-2;y<=2;++y)[loop]for(int x=-2;x<=2;++x) {
        if(x==0&&y==0)continue;
        const int2 pixel=int2(id.xy)+int2(x,y);if(any(pixel<0)||any(pixel>=int2(w,h)))continue;
        const float2 neighborUv=(float2(pixel)+.5)*texel;const float z=AoDepth(neighborUv);
        if(z>=19.999)continue;
        const float3 delta=AoReconstruct(neighborUv,z)-p;
        const float tolerance=max(aoSettings.y*.015,depth*.0001);
        const float plane=abs(dot(n,delta))/tolerance;
        const float normalWeight=pow(saturate(dot(n,AoNormal(neighborUv))),16);
        const float sampleWeight=exp(-float(x*x+y*y)*.22-plane*plane)*normalWeight;
        sum+=rawAo.Load(int3(pixel,0))*sampleWeight;weight+=sampleWeight;
    }
    outputAo[id.xy]=saturate(sum/weight);
}
