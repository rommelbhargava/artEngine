// Shared positive view-Z reconstruction and the separate SSAO fallback.
// GTAO is exclusively the original Intel XeGTAO compute pipeline.
Texture2D<float> sceneLinearDepth : register(t13);
float2 AoProject(float3 p) {
    return float2(p.x/(.75*cameraPositionAndAspect.w*p.z),-p.y/(.75*p.z))*.5+.5;
}
float3 AoReconstruct(float2 uv,float depth) {
    return float3((uv.x*2-1)*.75*cameraPositionAndAspect.w,(1-uv.y*2)*.75,1)*depth;
}
float AoDepth(float2 uv) {
    uint w,h;sceneLinearDepth.GetDimensions(w,h);
    return sceneLinearDepth.Load(int3(clamp(int2(uv*float2(w,h)),int2(0),int2(w-1,h-1)),0));
}
bool AoInside(float2 uv) {return all(uv>0)&&all(uv<1);}
float2 AoTexelCenter(float2 uv) {
    uint w,h;sceneLinearDepth.GetDimensions(w,h);
    return (floor(uv*float2(w,h))+.5)/float2(w,h);
}
float AoRotation(float3 p) {
    uint w,h;sceneLinearDepth.GetDimensions(w,h);
    const float2 pixel=floor(AoProject(p)*float2(w,h));
    return frac(52.9829189*frac(dot(pixel,float2(.06711056,.00583715))));
}
float3 AoNormal(float2 uv) {
    uint w,h;sceneLinearDepth.GetDimensions(w,h);const float2 texel=1.f/float2(w,h);
    const float3 p=AoReconstruct(uv,AoDepth(uv));
    const float3 left=p-AoReconstruct(uv-float2(texel.x,0),AoDepth(uv-float2(texel.x,0)));
    const float3 right=AoReconstruct(uv+float2(texel.x,0),AoDepth(uv+float2(texel.x,0)))-p;
    const float3 up=p-AoReconstruct(uv-float2(0,texel.y),AoDepth(uv-float2(0,texel.y)));
    const float3 down=AoReconstruct(uv+float2(0,texel.y),AoDepth(uv+float2(0,texel.y)))-p;
    const float3 dx=abs(left.z)<abs(right.z)?left:right,dy=abs(up.z)<abs(down.z)?up:down;
    const float3 normal=cross(dx,dy);
    if(dot(normal,normal)<1e-16)return normalize(-p);
    return normalize(normal)*(dot(normal,-p)<0?-1.f:1.f);
}
float SsaoVisibility(float3 p,float3 n) {
    const float radius=aoSettings.y,bias=max(radius*.025,1e-5);
    const float3 tangent=normalize(cross(abs(n.z)<.9?float3(0,0,1):float3(0,1,0),n));
    const float3 bitangent=cross(n,tangent);
    float blocked=0;
    // A spatial rotation breaks coherent sample bands without temporal flicker.
    const float rotation=AoRotation(p)*6.2831853;
    [loop]for(uint i=0;i<32;++i) {
        const float u=(float(i)+.5)/32,angle=float(i)*2.39996323+rotation;
        const float3 direction=tangent*(cos(angle)*sqrt(u))+bitangent*(sin(angle)*sqrt(u))+n*sqrt(1-u);
        const float3 sample=p+direction*radius;
        const float2 uv=AoProject(sample);
        if(sample.z<=0||!AoInside(uv))continue;
        const float2 center=AoTexelCenter(uv);
        const float depth=AoDepth(center);
        const float3 surface=AoReconstruct(center,depth);
        // Ignore samples under the receiver's tangent plane (self occlusion).
        if(dot(surface-p,n)<=bias)continue;
        const float range=1-smoothstep(radius*.5,radius,abs(depth-p.z));
        blocked+=(depth<sample.z-bias?1.f:0.f)*range;
    }
    return saturate(1-blocked/32);
}
float ScreenSpaceVisibility(float3 position,float3 normal) {
    if(aoSettings.x<.5||aoSettings.z<=0)return 1;
    const float visibility=SsaoVisibility(position,normal);
    return saturate(1-(1-visibility)*aoSettings.z);
}
