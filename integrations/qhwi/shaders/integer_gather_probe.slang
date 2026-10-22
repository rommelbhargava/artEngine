RWTexture2D<uint> destination : register(u0);
Texture2D<uint> source : register(t0);
SamplerState pointClamp : register(s0);
[shader("compute")][numthreads(4,4,1)]
void initializeMain(uint2 pixel:SV_DispatchThreadID) {destination[pixel]=pixel.y*4+pixel.x;}
[shader("compute")][numthreads(1,1,1)]
void computeMain() {
    const uint4 values=source.GatherRed(pointClamp,float2(.5,.5));
    [unroll]for(uint i=0;i<4;++i)destination[uint2(i,0)]=values[i];
}
