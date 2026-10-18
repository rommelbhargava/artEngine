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
    float3 h=normalize(v+l);
    float nl=saturate(dot(n,l)), nv=max(saturate(dot(n,v)),1e-4);
    float nh=saturate(dot(n,h)), vh=saturate(dot(v,h));
    float alpha=roughness*roughness, a2=alpha*alpha;
    float denominator=nh*nh*(a2-1.0)+1.0;
    float distribution=a2/max(3.14159265*denominator*denominator,1e-7);
    float visibility=0.5/max(nl*sqrt(nv*nv*(1.0-a2)+a2)+nv*sqrt(nl*nl*(1.0-a2)+a2),1e-5);
    float3 f0=lerp(float3(0.04),base.rgb,metallic);
    float3 fresnel=f0+(1.0-f0)*pow(1.0-vh,5.0);
    float3 diffuse=(1.0-fresnel)*(1.0-metallic)*base.rgb/3.14159265;
    float3 specular=distribution*visibility*fresnel;
    float ao=lerp(1.0,occlusionMap.Sample(materialSampler,input.uv).r,saturate(materialFactors.w));
    // Ambient is a fixed preview approximation; environment IBL remains a separate feature.
    float3 radiance=(diffuse+specular)*nl*sunDirectionAndIntensity.w*ShadowVisibility(input.shadowPosition,nl)
        +base.rgb*(1.0-metallic)*shadowSettings.z*ao;
    radiance+=emissiveMap.Sample(materialSampler,input.uv).rgb*materialEmissiveAndMode.xyz;
    float3 mapped=radiance/(1.0+radiance);
    return float4(EncodeSrgb(mapped.r),EncodeSrgb(mapped.g),EncodeSrgb(mapped.b),materialEmissiveAndMode.w > 1.5 ? base.a : 1.0);
}
