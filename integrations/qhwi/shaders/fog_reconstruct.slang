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
    int2 base=int2(floor(pos));float2 f=frac(pos);
    float4 result=0;float sum=0;float bestError=1e30;float4 nearest=0;
    for(int y=0;y<2;++y)for(int x=0;x<2;++x) {
        int2 q=clamp(base+int2(x,y),int2(0),lowSize-1);
        int2 depthPixel=clamp(int2((float2(q)+.5)*dimensions.xy/dimensions.zw),int2(0),fullSize-1);
        float d=fullDepth.Load(int3(depthPixel,0));float error=abs(d-center);
        float4 v=fogImage.Load(int3(q,0));
        if(error<bestError){bestError=error;nearest=v;}
        float w=(x!=0?f.x:1-f.x)*(y!=0?f.y:1-f.y);
        w*=exp(-error/max(center*.02,0.00005));result+=w*v;sum+=w;
    }
    return sum>1e-5?result/sum:nearest;
}
