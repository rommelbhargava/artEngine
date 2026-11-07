Texture2D<float4> fogImage : register(t0);
Texture2D<float> fullDepth : register(t1);
cbuffer Reconstruct : register(b0) { float4 dimensions; };
[shader("vertex")]
float4 vertexMain(uint id:SV_VertexID):SV_Position {
    float2 uv=float2((id<<1)&2,id&2);return float4(uv*float2(2,-2)+float2(-1,1),0,1);
}
[shader("pixel")]
float4 fragmentMain(float4 pixel:SV_Position):SV_Target {
    int2 fullSize=int2(dimensions.xy), lowSize=int2(dimensions.zw);
    int2 fullPixel=clamp(int2(pixel.xy),int2(0),fullSize-1);
    float center=fullDepth.Load(int3(fullPixel,0));
    float2 pos=(pixel.xy/dimensions.xy)*dimensions.zw-.5;
    int2 base=int2(floor(pos*.5))*2;
    float4 result=0;float sum=0;float bestError=1e30;float4 nearest=0;
    // Broad bilateral kernel suppresses high-frequency foliage stamping in
    // volumetric illumination while avoiding leakage across surface depths.
    for(int y=-4;y<=4;++y)for(int x=-4;x<=4;++x) {
        int2 q=clamp(base+int2(x,y)*2,int2(0),lowSize-1);
        int2 depthPixel=clamp(int2((float2(q)+.5)*dimensions.xy/dimensions.zw),int2(0),fullSize-1);
        float d=fullDepth.Load(int3(depthPixel,0));float error=abs(d-center);
        float4 v=fogImage.Load(int3(q,0));
        if(error<bestError){bestError=error;nearest=v;}
        float2 delta=float2(q)-pos;
        float w=exp(-.03125*dot(delta,delta));
        w*=exp(-error/max(center*.02,0.00005));result+=w*v;sum+=w;
    }
    return sum>1e-5?result/sum:nearest;
}
