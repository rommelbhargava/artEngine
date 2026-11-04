#include "ray_query.slang"
Texture2D<float> rayDepth : register(t0);
Texture2D<float4> rayEnvironmentDiffuse : register(t8);
Texture2D<float4> rayEnvironmentSpecular : register(t9);
RWTexture2D<float4> rayLighting : register(u0);
cbuffer RaySettings : register(b0) {
    float4 cameraPositionAspect,right,up,forward;
    float4 sun;
    float4 viewport; // width, height, ray bias, max ray distance
    float4 modes; // shadows, reflections, samples, vertex stride
    float4 environment; // gain, rotation radians, max mip, fallback ambient
    float4 options; // global sun-shadow enable, reserved
};
float2 RayEnvUv(float3 n) {
    float c=cos(environment.y),s=sin(environment.y);n=float3(c*n.x-s*n.z,n.y,s*n.x+c*n.z);
    return float2(atan2(n.x,n.z)/6.2831853+.5,acos(clamp(n.y,-1,1))/3.14159265);
}
float3 RayMiss(float3 direction,float roughness) {
    // GGX directions already integrate the BRDF; prefiltering again blurs twice.
    return rayEnvironmentSpecular.SampleLevel(raySampler,RayEnvUv(direction),0).rgb*environment.x;
}
float3 ShadeReflection(RayHit hit,float3 origin,float3 direction,float roughness) {
    if(!hit.found)return RayMiss(direction,roughness);
    RaySurface surface=RayEvaluate(hit,direction,uint(modes.w),0);
    if(surface.unlit)return surface.base+surface.emissive;
    float3 position=origin+direction*hit.t;
    float visibility=options.x>.5?RayVisibility(position+surface.geometric*viewport.z,sun.xyz,viewport.z,viewport.w,uint(modes.w)):1;
    float3 ambient=environment.x>0?rayEnvironmentDiffuse.SampleLevel(raySampler,RayEnvUv(surface.n),0).rgb*environment.x:float3(environment.w);
    float3 transmittedSun=0;
    if(surface.thin.transmission.w>0&&dot(surface.n,sun.xyz)<0){
        float t=options.x>.5?ThinSunVisibility(position,sun.xyz,viewport.z,viewport.w,uint(modes.w),hit.instance):1;
        transmittedSun=ThinDiffuse(surface.n,-direction,sun.xyz,surface.thin,surface.metallic)*sun.w*t;}
    return transmittedSun+RayCookTorrance(surface.n,-direction,sun.xyz,surface.base,surface.metallic,surface.roughness,surface.thin.transmission.w)*sun.w*visibility+
        (ambient*surface.base*(1-surface.thin.transmission.w)
            +(environment.x>0?rayEnvironmentDiffuse.SampleLevel(raySampler,RayEnvUv(-surface.n),0).rgb*environment.x:float3(environment.w))*ThinColor(surface.thin)*surface.thin.transmission.w)*(1-surface.metallic)+surface.emissive;
}
[shader("compute")][numthreads(8,8,1)]
void computeMain(uint3 id:SV_DispatchThreadID) {
    if(any(id.xy>=uint2(viewport.xy)))return;
    rayLighting[id.xy]=float4(0,0,0,1024);
    float rasterDepth=rayDepth.Load(int3(id.xy,0));
    if(rasterDepth>=19.999)return;
    float2 xy=(float2(id.xy)+.5)/viewport.xy*2-1;
    float3 direction=normalize(right.xyz*(xy.x*.75*cameraPositionAspect.w)-up.xyz*(xy.y*.75)+forward.xyz);
    float target=rasterDepth/max(dot(direction,forward.xyz),.01);
    float tolerance=max(8*viewport.z,target*.001);
    // Most primary rays already agree with raster depth. Keep the hardware's
    // ordinary closest-hit path and scan the small depth window only when needed.
    RayHit hit=TraceScene(cameraPositionAspect.xyz,direction,right.w,20/max(dot(direction,forward.xyz),.01),uint(modes.w),false);
    float directTolerance=max(2e-8,target*.000002);
    if(!hit.found||abs(hit.t-target)>directTolerance)
        hit=TraceRasterSurface(cameraPositionAspect.xyz,direction,target,tolerance,right.w,uint(modes.w));
    if(!hit.found){
        // LOD or numerical mismatch: retain environment reflections and evaluate
        // sun visibility at the actual raster position, not an unrelated hit.
        float3 position=cameraPositionAspect.xyz+direction*target+sun.xyz*(2*viewport.z);
        float visibility=options.x>.5&&modes.x>.5?RayVisibility(position,sun.xyz,viewport.z,viewport.w,uint(modes.w)):1;
        float transmitted=options.x>.5&&modes.x>.5?ThinSunVisibility(position,sun.xyz,viewport.z,viewport.w,uint(modes.w),0xffffffffu):1;
        rayLighting[id.xy]=float4(0,0,0,-(visibility*1024+round(saturate(transmitted)*1023)+1));
        return;
    }
    RaySurface surface=RayEvaluate(hit,direction,uint(modes.w),0);
    float3 position=cameraPositionAspect.xyz+direction*hit.t;
    float visibility=modes.x>.5?RayVisibility(position+surface.geometric*viewport.z,sun.xyz,viewport.z,viewport.w,uint(modes.w)):1;
    float transmitted=0;
    RayMaterial primaryMaterial=rayMaterials[rayMapping[hit.instance].x];
    if(ThinFactor(surface.thin,surface.metallic)>0)
        transmitted=modes.x>.5?ThinSunVisibility(position,sun.xyz,viewport.z,viewport.w,uint(modes.w),hit.instance):1;
    float3 result=0;
    if(modes.y>.5&&!surface.unlit) {
        float3 v=-direction,n=surface.n;
        float3 tangent=normalize(cross(abs(n.z)<.99?float3(0,0,1):float3(0,1,0),n));float3 bitangent=cross(n,tangent);
        uint count=uint(clamp(modes.z,1,8));float alpha=surface.roughness*surface.roughness;
        // Fixed stratified GGX NDF samples; no frame-dependent noise/history.
        float rotation=frac(52.9829189*frac(dot(float2(id.xy),float2(.06711056,.00583715))));
        float3 f0=lerp(float3(.04),surface.base,surface.metallic);
        float nv=max(dot(n,v),1e-5);
        for(uint i=0;i<count;++i) {
            float u=(float(i)+.5)/count,phi=6.2831853*frac(float(i)*.61803398875+rotation);
            float cosine=sqrt((1-u)/(1+(alpha*alpha-1)*u)),sine=sqrt(max(0,1-cosine*cosine));
            float3 h=normalize(tangent*cos(phi)*sine+bitangent*sin(phi)*sine+n*cosine);
            float vh=saturate(dot(v,h));float3 l=reflect(-v,h);float nl=dot(n,l);
            if(nl<=0||dot(l,surface.geometric)<=0)continue;
            float3 origin=position+surface.geometric*viewport.z;
            RayHit secondary=TraceScene(origin,l,viewport.z,viewport.w,uint(modes.w),false);
            float3 incoming=ShadeReflection(secondary,origin,l,surface.roughness);
            float a2=alpha*alpha;
            float gv=2*nv/max(nv+sqrt(a2+(1-a2)*nv*nv),1e-6);
            float gl=2*nl/max(nl+sqrt(a2+(1-a2)*nl*nl),1e-6);
            float3 fresnel=f0+(1-f0)*pow(1-vh,5);
            result+=incoming*fresnel*(gv*gl*vh/max(nv*dot(n,h),1e-5));
        }
        result/=count;
    }
    rayLighting[id.xy]=float4(max(result,0),visibility*1024+round(saturate(transmitted)*1023));
}
