#include "camera.slang"
#include "lighting.slang"
#include "instances.slang"
Texture2D<float> shadowMap : register(t5);
Texture2D<float4> baseMap : register(t0);
Texture2D<float4> metalRoughMap : register(t1);
Texture2D<float4> normalMap : register(t2);
Texture2D<float4> occlusionMap : register(t3);
Texture2D<float4> emissiveMap : register(t4);
SamplerState materialSampler : register(s0);
#include "clusters.slang"
StructuredBuffer<uint> clusterLists : register(t9);
Texture2D<float4> environmentDiffuse : register(t10);
Texture2D<float4> environmentSpecular : register(t11);
Texture2D<float4> environmentBrdf : register(t12);
float3 ToWorld(float3 v) {return cameraRight.xyz*v.x+cameraUp.xyz*v.y+cameraForward.xyz*v.z;}
float2 EnvironmentUv(float3 d) {
    const float c=cos(environmentSettings.y),s=sin(environmentSettings.y);
    d=float3(c*d.x-s*d.z,d.y,s*d.x+c*d.z);
    return float2(atan2(d.x,d.z)/6.28318530718+0.5,acos(clamp(d.y,-1.0,1.0))/3.14159265359);
}
float3 EnvironmentSample(Texture2D<float4> map,float3 d,float lod) {
    uint w,h,levels;map.GetDimensions(uint(lod),w,h,levels);
    float2 uv=EnvironmentUv(d);uv.y=clamp(uv.y,0.5/float(h),1.0-0.5/float(h));
    return map.SampleLevel(materialSampler,uv,lod).rgb;
}
float3 EnvironmentBrdf(float3 n,float3 v,float3 base,float metallic,float roughness,float ao) {
    const float nv=max(saturate(dot(n,v)),1e-4);
    const float3 f0=lerp(float3(.04),base,metallic);
    // Roughness-aware grazing Fresnel reserves energy for diffuse.
    const float3 f=f0+(max(float3(1-roughness),f0)-f0)*pow(1-nv,5);
    const float3 diffuse=EnvironmentSample(environmentDiffuse,ToWorld(n),0)*base*(1-metallic)*(1-f);
    const float3 reflected=reflect(-v,n);
    const float3 prefiltered=EnvironmentSample(environmentSpecular,ToWorld(reflected),roughness*environmentSettings.z);
    uint bw,bh;environmentBrdf.GetDimensions(bw,bh);
    const float2 halfTexel=0.5/float2(bw,bh);
    const float2 uv=clamp(float2(nv,roughness),halfTexel,1-halfTexel);
    const float2 ab=environmentBrdf.SampleLevel(materialSampler,uv,0).rg;
    return (diffuse+prefiltered*(f0*ab.x+ab.y))*ao*environmentSettings.x;
}
float3 DirectBrdf(float3 n,float3 v,float3 l,float3 base,float metallic,float roughness) {
    const float3 sum=v+l;
    const float3 h=sum*rsqrt(max(dot(sum,sum),1e-12));
    const float nl=saturate(dot(n,l)),nv=max(saturate(dot(n,v)),1e-4);
    const float nh=saturate(dot(n,h)),vh=saturate(dot(v,h));
    const float alpha=roughness*roughness,a2=alpha*alpha;
    const float denominator=nh*nh*(a2-1)+1;
    const float distribution=a2/max(3.14159265*denominator*denominator,1e-7);
    const float visibility=0.5/max(nl*sqrt(nv*nv*(1-a2)+a2)+nv*sqrt(nl*nl*(1-a2)+a2),1e-5);
    const float3 f0=lerp(float3(0.04),base,metallic);
    const float3 fresnel=f0+(1-f0)*pow(1-vh,5);
    return ((1-fresnel)*(1-metallic)*base/3.14159265+distribution*visibility*fresnel)*nl;
}
struct VertexInput {
    float3 position : POSITION;
    float3 normal : NORMAL;
    float4 baseColor : COLOR0;
    float2 uv : TEXCOORD1;
};
struct VertexOutput {
    float4 position : SV_Position;
    float3 normal : NORMAL;
    float4 baseColor : COLOR0;
    float3 viewPosition : TEXCOORD0;
    float3 shadowPosition : TEXCOORD5;
    float2 uv : TEXCOORD1;
};
[shader("vertex")]
VertexOutput vertexMain(VertexInput input,uint instance : SV_InstanceID) {
    float3 worldPosition=InstancePosition(input.position,instance);
    VertexOutput output;
    output.viewPosition=ToView(worldPosition-cameraPositionAndAspect.xyz);
    output.position=ProjectView(output.viewPosition);
    output.shadowPosition=ShadowProject(worldPosition);
    output.normal=ToView(InstanceNormal(input.normal,instance)); output.baseColor=input.baseColor;
    output.uv=input.uv;
    return output;
}
float ShadowVisibility(float3 p,float nl) {
    if(shadowSettings.x<0.5 || any(abs(p.xy)>1) || p.z<=0 || p.z>=1)return 1;
    float2 uv=p.xy*float2(0.5,-0.5)+0.5;
    int2 pixel=int2(uv*2048);
    float bias=shadowSettings.y*(1+2*(1-nl));
    float visibility=0;
    [unroll] for(int y=-1;y<=1;++y) [unroll] for(int x=-1;x<=1;++x) {
        int2 tap=pixel+int2(x,y);
        visibility+=any(tap<0)||any(tap>=2048)?1:(p.z-bias<=shadowMap.Load(int3(tap,0))?1:0);
    }
    return visibility/9;
}
float EncodeSrgb(float x) { return x <= 0.0031308 ? 12.92*x : 1.055*pow(x, 1.0/2.4)-0.055; }
[shader("fragment")]
float4 fragmentMain(VertexOutput input, bool frontFace : SV_IsFrontFace) : SV_Target0 {
    float4 base = baseMap.Sample(materialSampler,input.uv) * input.baseColor;
    if (materialEmissiveAndMode.w > 0.5 && materialEmissiveAndMode.w < 1.5) clip(base.a-materialCutoff.x);
    if(materialCutoff.z>0.5)
        return float4(EncodeSrgb(base.r),EncodeSrgb(base.g),EncodeSrgb(base.b),materialEmissiveAndMode.w>1.5?base.a:1);
    float4 mr = metalRoughMap.Sample(materialSampler,input.uv);
    float metallic = saturate(materialFactors.x * mr.b);
    float roughness = clamp(materialFactors.y * mr.g,0.045,1.0);
    float3 n = normalize(input.normal) * (frontFace ? 1.0 : -1.0);
    // Derivative tangent frame preserves mirrored UVs without requiring authored tangents.
    float3 dpdx=ddx(input.viewPosition), dpdy=ddy(input.viewPosition);
    float2 dtdx=ddx(input.uv), dtdy=ddy(input.uv);
    float determinant=dtdx.x*dtdy.y-dtdx.y*dtdy.x;
    float3 tangent=(dpdx*dtdy.y-dpdy*dtdx.y);
    tangent-=n*dot(n,tangent);
    if (abs(determinant)>1e-8 && dot(tangent,tangent)>1e-10) {
        tangent=normalize(tangent)*sign(determinant);
        float3 bitangent=normalize(cross(n,tangent))*sign(determinant);
        float3 mapped=normalMap.Sample(materialSampler,input.uv).xyz*2.0-1.0;
        mapped.xy*=materialFactors.z;
        n=normalize(tangent*mapped.x+bitangent*mapped.y+n*mapped.z);
    }
    float3 v=normalize(-input.viewPosition);
    float3 l=normalize(ToView(sunDirectionAndIntensity.xyz));
    float nl=saturate(dot(n,l));
    float ao=lerp(1.0,occlusionMap.Sample(materialSampler,input.uv).r,saturate(materialFactors.w));
    // Material AO affects indirect light only; no screen-space/GI occlusion yet.
    float3 radiance=DirectBrdf(n,v,l,base.rgb,metallic,roughness)*sunDirectionAndIntensity.w*ShadowVisibility(input.shadowPosition,nl)
        +(environmentSettings.x>0 ? EnvironmentBrdf(n,v,base.rgb,metallic,roughness,ao)
            : base.rgb*(1.0-metallic)*shadowSettings.z*ao);
    // Keep the zero-local-light path identical to directional-only shading.
    const uint total=min(uint(localSettings.x),64u);
    uint count=total,offset=0;
    bool useList=clusterShape.x>0;
    if(useList) {
        offset=FragmentCluster(input.position.xy,input.viewPosition.z)*(uint(clusterShape.w)+1);
        count=clusterLists[offset];
        if(count>uint(clusterShape.w)) {useList=false;count=total;}
    }
    [loop] for(uint entry=0;entry<count;++entry) {
        const uint i=useList?clusterLists[offset+1+entry]:entry;
        const LocalLightData light=localLights[i];
        const bool spot=light.coneTypeMinimum.y>0.5;
        if((spot?localSettings.z:localSettings.y)<0.5||localSettings.w<=0)continue;
        const float3 toLight=ToView(light.positionRange.xyz-cameraPositionAndAspect.xyz)-input.viewPosition;
        const float distanceSquared=dot(toLight,toLight);
        const float rangeSquared=light.positionRange.w*light.positionRange.w;
        if(distanceSquared>=rangeSquared)continue;
        const float3 direction=toLight*rsqrt(max(distanceSquared,1e-20));
        const float ratio=distanceSquared/rangeSquared;
        const float window=saturate(1-ratio*ratio);
        float attenuation=window*window/max(distanceSquared,light.coneTypeMinimum.z);
        if(spot) {
            const float cosine=dot(-direction,ToView(light.directionOuter.xyz));
            const float cone=saturate((cosine-light.directionOuter.w)/(light.coneTypeMinimum.x-light.directionOuter.w));
            attenuation*=cone*cone*(3-2*cone);
        }
        radiance+=DirectBrdf(n,v,direction,base.rgb,metallic,roughness)*light.colorIntensity.rgb*
            (light.colorIntensity.w*attenuation*localSettings.w);
    }
    radiance+=emissiveMap.Sample(materialSampler,input.uv).rgb*materialEmissiveAndMode.xyz;
    float3 mapped=radiance/(1.0+radiance);
    return float4(EncodeSrgb(mapped.r),EncodeSrgb(mapped.g),EncodeSrgb(mapped.b),materialEmissiveAndMode.w > 1.5 ? base.a : 1.0);
}
