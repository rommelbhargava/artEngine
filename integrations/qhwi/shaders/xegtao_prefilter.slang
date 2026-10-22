#include "xegtao_common.slang"
Texture2D<float> sourceDepth : register(t0);
RWTexture2D<float> depth0 : register(u0);
RWTexture2D<float> depth1 : register(u1);
RWTexture2D<float> depth2 : register(u2);
RWTexture2D<float> depth3 : register(u3);
RWTexture2D<float> depth4 : register(u4);
[shader("compute")][numthreads(8,8,1)]
void computeMain(uint2 id:SV_DispatchThreadID,uint2 local:SV_GroupThreadID) {
    XeGTAO_PrefilterDepths16x16(id,local,xe,sourceDepth,pointClamp,depth0,depth1,depth2,depth3,depth4);
}
