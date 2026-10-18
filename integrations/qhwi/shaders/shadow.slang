#include "lighting.slang"
#include "instances.slang"
Texture2D<float4> baseMap : register(t0);
SamplerState materialSampler : register(s0);
struct VertexInput {
    float3 position : POSITION;
    float4 baseColor : COLOR0;
    float2 uv : TEXCOORD1;
};
struct VertexOutput {
    float4 position : SV_Position;
    float2 uv : TEXCOORD0;
    float3 cutout : TEXCOORD1;
};
[shader("vertex")]
VertexOutput vertexMain(VertexInput input,uint instance : SV_InstanceID) {
    VertexOutput output;
    output.position=float4(ShadowProject(InstancePosition(input.position,instance)),1);
    output.uv=input.uv;
    output.cutout=float3(materialEmissiveAndMode.w,materialCutoff.x,input.baseColor.a);
    return output;
}
[shader("fragment")]
void fragmentMain(VertexOutput input) {
    if(input.cutout.x>0.5 && input.cutout.x<1.5)
        clip(baseMap.Sample(materialSampler,input.uv).a*input.cutout.z-input.cutout.y);
}
