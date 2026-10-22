#include "camera.slang"
#include "clusters.slang"
#include "ambient_occlusion.slang"
RWTexture2D<float> outputAo : register(u0);
[shader("compute")]
[numthreads(8,8,1)]
void computeMain(uint3 id:SV_DispatchThreadID) {
    uint width,height;outputAo.GetDimensions(width,height);
    if(id.x>=width||id.y>=height)return;
    const float2 texel=1.f/float2(width,height),uv=(float2(id.xy)+.5)*texel;
    const float depth=AoDepth(uv);
    if(depth>=19.999||aoSettings.x<.5||aoSettings.z<=0){outputAo[id.xy]=1;return;}
    const float3 p=AoReconstruct(uv,depth);
    outputAo[id.xy]=ScreenSpaceVisibility(p,AoNormal(uv));
}
