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
<<<<<<< HEAD
    outputAo[id.xy]=ScreenSpaceVisibility(p,AoNormal(uv));
=======
    const float3 left=p-AoReconstruct(uv-float2(texel.x,0),AoDepth(uv-float2(texel.x,0)));
    const float3 right=AoReconstruct(uv+float2(texel.x,0),AoDepth(uv+float2(texel.x,0)))-p;
    const float3 up=p-AoReconstruct(uv-float2(0,texel.y),AoDepth(uv-float2(0,texel.y)));
    const float3 down=AoReconstruct(uv+float2(0,texel.y),AoDepth(uv+float2(0,texel.y)))-p;
    const float3 dx=abs(left.z)<abs(right.z)?left:right;
    const float3 dy=abs(up.z)<abs(down.z)?up:down;
    float3 normal=cross(dx,dy);
    if(dot(normal,normal)<1e-16){outputAo[id.xy]=1;return;}
    normal=normalize(normal);if(dot(normal,-p)<0)normal=-normal;
    outputAo[id.xy]=ScreenSpaceVisibility(p,normal);
>>>>>>> 0b7307c (Implement shared-depth SSAO and GTAO with GPU readback validation)
}
