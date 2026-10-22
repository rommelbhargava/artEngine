#include "clusters.slang"
Texture2D<uint> packedAo : register(t0);
Texture2D<float> linearDepth : register(t13);
RWTexture2D<float> outputAo : register(u0);
[shader("compute")][numthreads(8,8,1)]
void computeMain(uint3 id:SV_DispatchThreadID) {
    uint w,h;outputAo.GetDimensions(w,h);if(id.x>=w||id.y>=h)return;
    const float visibility=saturate(float(packedAo.Load(int3(id.xy,0)))/255.f);
    outputAo[id.xy]=linearDepth.Load(int3(id.xy,0))>=19.999?1.f:saturate(1-(1-visibility)*aoSettings.z);
}
