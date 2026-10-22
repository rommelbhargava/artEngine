#include "xegtao_common.slang"
Texture2D<float> workingDepth : register(t0);
RWTexture2D<uint> workingAo : register(u0);
RWTexture2D<unorm float> workingEdges : register(u1);
[shader("compute")][numthreads(8,8,1)]
void computeMain(uint2 pixel:SV_DispatchThreadID) {
    if(any(pixel>=uint2(xe.ViewportSize)))return;
    uint index=HilbertIndex(pixel.x,pixel.y);
    // No animated noise without TAA. Engine AO history reprojects this fixed
    // spatial sequence; it does not pretend to be upstream TAA.
    float2 noise=frac(.5+float(index)*float2(.7548776662466928,.5698402909980533));
    XeGTAO_MainPass(pixel,3,3,noise,float3(0,0,-1),xe,workingDepth,pointClamp,workingAo,workingEdges);
}
