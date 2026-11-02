RWTexture2D<float4> output : register(u0);
cbuffer Settings:register(b0){float4 viewport;};
[shader("compute")][numthreads(8,8,1)]
void computeMain(uint3 id:SV_DispatchThreadID){if(all(id.xy<uint2(viewport.xy)))output[id.xy]=float4(0,0,0,1024);}
