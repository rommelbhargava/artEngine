// Exact homogeneous box extinction; constant source color, no light marching.
Texture2D<float> sceneDepth : register(t0);
cbuffer FogSettings : register(b0) {
    float4 cameraPositionAndAspect,cameraRight,cameraUp,cameraForward;
    float4 viewport; // width, height, active box count, reserved
};
struct FogBoxData {float4 centerDensity,halfSizeEnabled,color;};
// QHWI's deferred encoder allows at most 128 bytes in any one update.
cbuffer FirstBoxes : register(b1) {FogBoxData firstBoxes[2];};
cbuffer LastBox : register(b2) {FogBoxData lastBox;};
FogBoxData GetBox(uint i) {if(i<2)return firstBoxes[i];return lastBox;}
[shader("vertex")]
float4 vertexMain(uint id:SV_VertexID):SV_Position {
    float2 uv=float2((id<<1)&2,id&2);
    return float4(uv*float2(2,-2)+float2(-1,1),0,1);
}
float2 Interval(float3 origin,float3 ray,float3 center,float3 halfSize,float end) {
    float lo=0,hi=end;
    for(uint axis=0;axis<3;++axis) {
        float relative=origin[axis]-center[axis];
        if(abs(ray[axis])<1e-8){if(abs(relative)>halfSize[axis])return 0;}
        else {
            float a=(-halfSize[axis]-relative)/ray[axis],b=(halfSize[axis]-relative)/ray[axis];
            lo=max(lo,min(a,b));hi=min(hi,max(a,b));
        }
    }
    return hi>lo?float2(lo,hi):float2(0);
}
[shader("pixel")]
float4 fragmentMain(float4 pixel:SV_Position):SV_Target {
    float2 ndc=pixel.xy/viewport.xy*2-1;
    float3 viewRay=normalize(float3(ndc.x*.75*cameraPositionAndAspect.w,-ndc.y*.75,1));
    float3 ray=cameraRight.xyz*viewRay.x+cameraUp.xyz*viewRay.y+cameraForward.xyz*viewRay.z;
    float end=sceneDepth.Load(int3(int2(pixel.xy),0))/viewRay.z;
    float2 spans[3];float boundaries[6];
    for(uint i=0;i<3;++i) {
        spans[i]=0;
        FogBoxData box=GetBox(i);
        if(i<uint(viewport.z)&&box.halfSizeEnabled.w>.5&&box.centerDensity.w>0)
            spans[i]=Interval(cameraPositionAndAspect.xyz,ray,box.centerDensity.xyz,box.halfSizeEnabled.xyz,end);
        boundaries[i*2]=spans[i].x;boundaries[i*2+1]=spans[i].y;
    }
    // Split at every boundary: overlapping volumes mix by extinction, independent
    // of placement order, including when the camera is inside a box.
    for(uint i=0;i<5;++i)for(uint j=0;j<5-i;++j)if(boundaries[j]>boundaries[j+1]) {
        float temp=boundaries[j];boundaries[j]=boundaries[j+1];boundaries[j+1]=temp;
    }
    float transmittance=1;float3 source=0;
    for(uint segment=1;segment<6;++segment) {
        float a=boundaries[segment-1],b=boundaries[segment],mid=(a+b)*.5;
        float extinction=0;float3 weightedColor=0;
        for(uint i=0;i<3;++i)if(mid>spans[i].x&&mid<spans[i].y) {
            FogBoxData box=GetBox(i);
            float density=box.centerDensity.w;
            extinction+=density;weightedColor+=box.color.rgb*density;
        }
        if(extinction>0) {
            float opacity=1-exp(-extinction*(b-a));
            source+=transmittance*opacity*(weightedColor/extinction);
            transmittance*=1-opacity;
        }
    }
    return float4(source,1-transmittance);
}
