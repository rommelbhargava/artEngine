Texture2D<float> depth : register(t0);
RWTexture2D<float> tiles : register(u0);
cbuffer Settings : register(b0) { uint width, height, unused0, unused1; };
[numthreads(8,8,1)]
void computeMain(uint3 id : SV_DispatchThreadID) {
    uint2 origin=id.xy*16;
    if(any(origin>=uint2(width,height)))return;
    float farthest=0;
    for(uint y=origin.y;y<min(origin.y+16,height);++y)
        for(uint x=origin.x;x<min(origin.x+16,width);++x) {
            float z=depth.Load(int3(x,y,0));
            farthest=max(farthest,isfinite(z)&&z>0?z:20.0);
        }
    tiles[id.xy]=farthest;
}
