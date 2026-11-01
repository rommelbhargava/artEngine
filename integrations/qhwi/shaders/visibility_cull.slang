#include "camera.slang"
Texture2D<float> tiles : register(t0);
struct Bounds {float4 center;float4 extent;};
StructuredBuffer<Bounds> bounds : register(t1);
// index count, first index, first visible ID, visible count
StructuredBuffer<uint4> draws : register(t2);
RWStructuredBuffer<uint> ids : register(u0);
struct Arguments {uint indices,instances,first;int base;uint firstInstance;};
RWStructuredBuffer<Arguments> args : register(u1);
cbuffer Settings : register(b1) {uint width,height,drawCount,unused;};
bool Hidden(uint instance) {
    Bounds b=bounds[instance];
    if(any(b.extent.xyz<0)||!all(isfinite(b.center.xyz))||!all(isfinite(b.extent.xyz)))return false;
    float2 lo=float2(1e20),hi=float2(-1e20);float nearZ=20;
    for(uint corner=0;corner<8;++corner) {
        float3 sign=float3(((corner&1)!=0)?1:-1,((corner&2)!=0)?1:-1,((corner&4)!=0)?1:-1);
        float3 v=ToView(b.center.xyz+sign*b.extent.xyz-cameraPositionAndAspect.xyz);
        // Near-plane crossings and camera-inside bounds must stay visible.
        if(v.z<=max(cameraRight.w,.000001))return false;
        nearZ=min(nearZ,v.z);
        float2 pixel=(float2(v.x/(.75*cameraPositionAndAspect.w*v.z),-v.y/(.75*v.z))*.5+.5)*float2(width,height);
        lo=min(lo,pixel);hi=max(hi,pixel);
    }
    int2 first=clamp(int2(floor(lo))-1,int2(0),int2(width-1,height-1))/16;
    int2 last=clamp(int2(ceil(hi))+1,int2(0),int2(width-1,height-1))/16;
    // Max-reduced tiles include every covered pixel, including background holes.
    for(int y=first.y;y<=last.y;++y)for(int x=first.x;x<=last.x;++x)
        if(nearZ<=tiles.Load(int3(x,y,0))+max(.00001,nearZ*.00001))return false;
    return true;
}
groupshared uint waveTotals[16];
groupshared uint outputCount;
[numthreads(64,1,1)]
void computeMain(uint3 group:SV_GroupID,uint lane:SV_GroupIndex) {
    uint4 d=draws[group.x];
    if(lane==0)outputCount=0;
    GroupMemoryBarrierWithGroupSync();
    for(uint chunk=0;chunk<d.w;chunk+=64){
        uint i=chunk+lane;
        uint instance=i<d.w?ids[d.z+i]:0;
        bool keep=i<d.w&&!Hidden(instance);
        uint prefix=WavePrefixCountBits(keep);
        uint waveSize=WaveGetLaneCount(),wave=lane/waveSize;
        uint waveTotal=WaveActiveCountBits(keep);
        if(WaveIsFirstLane())waveTotals[wave]=waveTotal;
        GroupMemoryBarrierWithGroupSync();
        // Wave-prefix plus preceding wave totals keeps original instance order.
        for(uint w=0;w<wave;++w)prefix+=waveTotals[w];
        uint base=outputCount;
        if(keep)ids[d.z+base+prefix]=instance;
        GroupMemoryBarrierWithGroupSync();
        if(lane==0){uint total=0;for(uint w=0;w<(64+waveSize-1)/waveSize;++w)total+=waveTotals[w];outputCount=base+total;}
        GroupMemoryBarrierWithGroupSync();
    }
    if(lane==0){Arguments a;a.indices=d.x;a.instances=outputCount;a.first=d.y;a.base=0;a.firstInstance=0;args[group.x]=a;}
}
