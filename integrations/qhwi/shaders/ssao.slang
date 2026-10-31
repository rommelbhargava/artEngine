// View-space hemisphere SSAO. Positive Z, standard projection, no temporal history.
Texture2D<float> sceneDepth : register(t0);
RWTexture2D<float> aoOutput : register(u0);
cbuffer Settings : register(b0) {
    float4 viewport; // width, height, radius, strength
    float4 options;  // enable, bias, far distance, reserved
};
float3 Position(int2 p,float z) {
    float2 ndc=(float2(p)+.5)/viewport.xy*2-1;
    return float3(ndc.x*.75*(viewport.x/viewport.y)*z,-ndc.y*.75*z,z);
}
float3 Fetch(int2 p) {p=clamp(p,int2(0),int2(viewport.xy)-1);return Position(p,sceneDepth.Load(int3(p,0)));}
[shader("compute")]
[numthreads(8,8,1)]
void computeMain(uint3 tid:SV_DispatchThreadID) {
    int2 pixel=int2(tid.xy);
    if(any(pixel>=int2(viewport.xy)))return;
    float z=sceneDepth.Load(int3(pixel,0));
    if(options.x<.5||z>=options.z-.001){aoOutput[pixel]=1;return;}
    float3 center=Position(pixel,z);
    float3 left=Fetch(pixel-int2(1,0)),right=Fetch(pixel+int2(1,0));
    float3 up=Fetch(pixel-int2(0,1)),down=Fetch(pixel+int2(0,1));
    float3 dx=abs(left.z-z)<abs(right.z-z)?center-left:right-center;
    float3 dy=abs(up.z-z)<abs(down.z-z)?center-up:down-center;
    // Scene normalization and resolution can make pixel derivatives tiny.
    // Test their angle, not their world-space area: an absolute cross-product
    // threshold incorrectly rejects valid nearby surfaces (white AO).
    float dxScale=max(abs(dx.x),max(abs(dx.y),abs(dx.z)));
    float dyScale=max(abs(dy.x),max(abs(dy.y),abs(dy.z)));
    if(dxScale==0||dyScale==0){aoOutput[pixel]=1;return;}
    float3 normal=cross(dx/dxScale,dy/dyScale);
    if(dot(normal,normal)<1e-12){aoOutput[pixel]=1;return;}
    normal=normalize(normal);if(dot(normal,-center)<0)normal=-normal;
    float3 tangent=normalize(cross(abs(normal.z)<.99?float3(0,0,1):float3(0,1,0),normal));
    float3 bitangent=cross(normal,tangent);
    float occlusion=0,weight=0;
    // Fixed per-pixel orientation, no frame-dependent noise or world-space offset.
    float rotation=frac(52.9829189*frac(dot(float2(pixel),float2(.06711056,.00583715))))*6.2831853;
    for(uint i=0;i<16;++i) {
        float u=(float(i)+.5)/16,angle=float(i)*2.3999632+rotation;
        float3 direction=tangent*(sqrt(u)*cos(angle))+bitangent*(sqrt(u)*sin(angle))+normal*sqrt(1-u);
        float3 samplePosition=center+direction*viewport.z*(.2+.8*u*u);
        if(samplePosition.z<=0)continue;
        float2 uv=float2(samplePosition.x/(.75*(viewport.x/viewport.y)*samplePosition.z),-samplePosition.y/(.75*samplePosition.z))*.5+.5;
        if(any(uv<0)||any(uv>=1))continue;
        float sampleDepth=sceneDepth.Load(int3(int2(uv*viewport.xy),0));
        float rangeWeight=saturate(1-abs(sampleDepth-z)/max(viewport.z,1e-6));
        occlusion+=(sampleDepth<samplePosition.z-options.y?1:0)*rangeWeight;
        weight+=1;
    }
    aoOutput[pixel]=saturate(1-viewport.w*occlusion/max(weight,1));
}
