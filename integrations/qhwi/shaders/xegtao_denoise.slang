#include "xegtao_common.slang"
Texture2D<uint> workingAo : register(t0);
Texture2D<float> workingEdges : register(t1);
RWTexture2D<uint> outputAo : register(u0);
[shader("compute")][numthreads(8,8,1)]
void computeMain(uint2 id:SV_DispatchThreadID) {
    const uint2 pixel=id*uint2(2,1);
    if(any(pixel>=uint2(xe.ViewportSize)))return;
    XeGTAO_Denoise(pixel,xe,workingAo,workingEdges,pointClamp,outputAo,XE_FINAL!=0);
}
