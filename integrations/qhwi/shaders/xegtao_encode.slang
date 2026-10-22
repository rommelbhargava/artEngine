Texture2D<float> linearDepth : register(t13);
RWTexture2D<float> encodedDepth : register(u0);
[shader("compute")][numthreads(8,8,1)]
void computeMain(uint3 id:SV_DispatchThreadID) {
    uint w,h;encodedDepth.GetDimensions(w,h);if(id.x>=w||id.y>=h)return;
    // The original linearizer is mul/(add-depth). mul=1, add=0 and
    // depth=-1/Z preserve our linear R32 depth without far-plane cancellation.
    encodedDepth[id.xy]=-rcp(max(linearDepth.Load(int3(id.xy,0)),1e-6));
}
