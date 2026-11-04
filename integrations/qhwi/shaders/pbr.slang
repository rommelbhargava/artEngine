#include "camera.slang"
#include "lighting.slang"
#include "instances.slang"
#include "thin_material.slang"
StructuredBuffer<ThinMaterial> thinMaterials : register(t15);
Texture2D<float4> thinColorMap : register(t16);
Texture2D<float4> thinFactorMap : register(t17);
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
Texture2D<float> screenOcclusion : register(t13);
Texture2D<float4> rayLightingResult : register(t14);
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
// Few-sample one-bounce RT is a glossy reflection path, not a replacement
// for broad rough-surface environment specular. Fade both terms with one weight.
float RayReflectionWeight(float roughness,float rayValid) {
    return rayValid>0&&raySettings.y>.5&&materialEmissiveAndMode.w<1.5
        ? (1-smoothstep(.35,.8,roughness))*saturate(raySettings.z):0;
}
float3 EnvironmentBrdf(float3 n,float3 v,float3 base,float metallic,float roughness,float ao,ThinMaterial thin,float rayValid) {
    const float nv=max(saturate(dot(n,v)),1e-4);
    const float3 f0=lerp(float3(.04),base,metallic);
    // Roughness-aware grazing Fresnel reserves energy for diffuse.
    const float3 f=f0+(max(float3(1-roughness),f0)-f0)*pow(1-nv,5);
    const float3 diffuse=(EnvironmentSample(environmentDiffuse,ToWorld(n),0)*base*(1-thin.transmission.w)
        +EnvironmentSample(environmentDiffuse,ToWorld(-n),0)*ThinColor(thin)*thin.transmission.w)*(1-metallic)*(1-f);
    const float3 reflected=reflect(-v,n);
    const float3 prefiltered=EnvironmentSample(environmentSpecular,ToWorld(reflected),roughness*environmentSettings.z);
    uint bw,bh;environmentBrdf.GetDimensions(bw,bh);
    const float2 halfTexel=0.5/float2(bw,bh);
    const float2 uv=clamp(float2(nv,roughness),halfTexel,1-halfTexel);
    const float2 ab=environmentBrdf.SampleLevel(materialSampler,uv,0).rg;
    return (diffuse+((1-RayReflectionWeight(roughness,rayValid))*prefiltered*(f0*ab.x+ab.y)))*ao*environmentSettings.x;
}
float3 DirectBrdf(float3 n,float3 v,float3 l,float3 base,float metallic,float roughness,ThinMaterial thin) {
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
    return ((1-fresnel)*(1-metallic)*(1-thin.transmission.w)*base/3.14159265+distribution*visibility*fresnel)*nl;
}
#include "ltc.slang"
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
    nointerpolation uint selected : TEXCOORD6;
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
    output.selected=ResolveInstanceId(instance)==asuint(materialCutoff.w);
    output.uv=input.uv;
    return output;
}
uint CascadeIndex(float depth) {
    return min(uint(depth>cascadeSplits.x)+uint(depth>cascadeSplits.y)+uint(depth>cascadeSplits.z),3u);
}
float CascadeSample(uint cascade,float3 world,float nl) {
    float3 p=ShadowProject(world);
    if(cascade>0){const uint row=(cascade-1)*3;float4 w=float4(world,1);p=float3(dot(cascadeRows[row],w),dot(cascadeRows[row+1],w),dot(cascadeRows[row+2],w));}
    if(any(abs(p.xy)>1)||p.z<=0||p.z>=1)return 1;
    float2 uv=p.xy*float2(.5,-.5)+.5;
    int2 pixel=clamp(int2(uv*2048),int2(0),int2(2047));
    const int2 tile=cascadeSettings.x>0?int2(cascade%2,cascade/2)*2048:int2(0);
    const float bias=shadowSettings.y*(1+2*(1-nl));float visibility=0;
    [unroll]for(int y=-1;y<=1;++y)[unroll]for(int x=-1;x<=1;++x){
        // Clamp taps within the tile: neighboring cascades can never bleed in.
        int2 tap=clamp(pixel+int2(x,y),int2(0),int2(2047))+tile;
        visibility+=p.z-bias<=shadowMap.Load(int3(tap,0))?1:0;
    }
    return visibility/9;
}
float ShadowVisibility(float3 viewPosition,float nl) {
    if(shadowSettings.x<.5)return 1;
    if(raySettings.x>.5&&materialEmissiveAndMode.w<1.5) {
        float2 xy=float2(viewPosition.x/(.75*cameraPositionAndAspect.w*viewPosition.z),-viewPosition.y/(.75*viewPosition.z))*.5+.5;
        int2 pixel=clamp(int2(xy*clusterViewport.xy),int2(0),int2(clusterViewport.xy)-1);
        float packed=rayLightingResult.Load(int3(pixel,0)).a;
        return floor((packed<0?-packed-1:packed)/1024);
    }
    const float3 world=ToWorld(viewPosition)+cameraPositionAndAspect.xyz;
    if(cascadeSettings.x<.5)return CascadeSample(0,world,nl);
    const float depth=viewPosition.z;
    if(depth>cascadeSplits.w)return 1;
    const uint c=CascadeIndex(depth);
    float value=CascadeSample(c,world,nl);
    const float lo=c==0?cascadeSettings.w:cascadeSplits[max(int(c)-1,0)];
    const float width=(cascadeSplits[c]-lo)*cascadeSettings.y;
    if(c<3&&width>0&&depth>cascadeSplits[c]-width){
        float t=smoothstep(cascadeSplits[c]-width,cascadeSplits[c],depth);
        value=lerp(value,CascadeSample(c+1,world,nl),t);
    }
    if(c==3&&width>0)value=lerp(value,1.0,smoothstep(cascadeSplits.w-width,cascadeSplits.w,depth));
    return value;
}
float EncodeSrgb(float x) { return x <= 0.0031308 ? 12.92*x : 1.055*pow(x, 1.0/2.4)-0.055; }
[shader("fragment")]
float4 fragmentMain(VertexOutput input, bool frontFace : SV_IsFrontFace) : SV_Target0 {
    float4 base = baseMap.Sample(materialSampler,input.uv) * input.baseColor;
    if (materialEmissiveAndMode.w > 0.5 && materialEmissiveAndMode.w < 1.5) clip(base.a-materialCutoff.x);
    // Prepass uses the same shader interface and alpha clipping as the scene.
    if(materialCutoff.z<0) return float4(input.viewPosition.z,0,0,1);
    float screenAo=screenOcclusion.Load(int3(int2(input.position.xy),0));
    if(materialCutoff.z>1.5)return float4(screenAo.xxx,1);
    if(materialCutoff.z>0.5)
        return float4(EncodeSrgb(base.r),EncodeSrgb(base.g),EncodeSrgb(base.b),materialEmissiveAndMode.w>1.5?base.a:1);
    ThinMaterial thin=thinMaterials[0];
    if(thin.transmission.w>0){thin.transmission.rgb*=thinColorMap.Sample(materialSampler,input.uv).rgb;
        thin.transmission.w*=thinFactorMap.Sample(materialSampler,input.uv).a;}
    float4 rayPixel=rayLightingResult.Load(int3(int2(input.position.xy),0));
    float rayValid=rayPixel.a<0?0:1;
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
    ao*=screenAo;
    // Material AO affects indirect light only; no screen-space/GI occlusion yet.
    float3 radiance=DirectBrdf(n,v,l,base.rgb,metallic,roughness,thin)*sunDirectionAndIntensity.w*ShadowVisibility(input.viewPosition,nl)
        +(environmentSettings.x>0 ? EnvironmentBrdf(n,v,base.rgb,metallic,roughness,ao,thin,rayValid)
            : (base.rgb*(1-thin.transmission.w)+ThinColor(thin)*thin.transmission.w)*(1.0-metallic)*shadowSettings.z*ao);
    // Direct diffuse backlighting for explicitly tagged thin fabric/leaves.
    // This term is shadowed separately from opaque surface reflection.
    if(thin.transmission.w>0){
        float back=saturate(-dot(n,l));
        float transmissionVisibility=0;
        if(shadowSettings.x<.5)transmissionVisibility=1;
        else if(raySettings.x>.5&&materialEmissiveAndMode.w<1.5){float packed=rayPixel.a;packed=packed<0?-packed-1:packed;transmissionVisibility=fmod(packed,1024)/1023;}
        else transmissionVisibility=ShadowVisibility(input.viewPosition+l*shadowSettings.y*4,back);
        radiance+=ThinDiffuse(n,v,l,thin,metallic)*sunDirectionAndIntensity.w*transmissionVisibility;
    }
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
        if(light.coneTypeMinimum.w>1.5){
            if(environmentSettings.w>.5&&localSettings.w>0)radiance+=RectangleLighting(light,input.viewPosition,n,v,base.rgb,metallic,roughness,thin)*localSettings.w;
            continue;
        }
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
        radiance+=(DirectBrdf(n,v,direction,base.rgb,metallic,roughness,thin)
            +ThinDiffuse(n,v,direction,thin,metallic))*light.colorIntensity.rgb*
            (light.colorIntensity.w*attenuation*localSettings.w);
    }
    if(raySettings.y>.5&&materialEmissiveAndMode.w<1.5)radiance+=rayPixel.rgb*ao*RayReflectionWeight(roughness,rayValid)*max(1.f,raySettings.z);
    radiance+=emissiveMap.Sample(materialSampler,input.uv).rgb*materialEmissiveAndMode.xyz;
    if(input.selected!=0) {
        const float rim=pow(1-saturate(dot(n,v)),3);
        radiance+=float3(1.0,.42,.03)*(.18+2.8*rim);
    }
    if(cascadeSettings.z>.5&&cascadeSettings.x>0){
        const float3 colors[4]={float3(1,.15,.15),float3(.15,1,.15),float3(.15,.3,1),float3(1,.8,.1)};
        radiance=lerp(radiance,colors[CascadeIndex(input.viewPosition.z)],.65);
    }
    float3 mapped=radiance/(1.0+radiance);
    return float4(EncodeSrgb(mapped.r),EncodeSrgb(mapped.g),EncodeSrgb(mapped.b),materialEmissiveAndMode.w > 1.5 ? base.a : 1.0);
}
