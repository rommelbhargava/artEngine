// Reusable camera depth producer for AO and future screen-space consumers.
#include "camera.slang"
#include "lighting.slang"
#include "instances.slang"
Texture2D<float4> baseMap : register(t0);
SamplerState materialSampler : register(s0);
struct VertexInput {float3 position:POSITION;float4 baseColor:COLOR0;float2 uv:TEXCOORD1;};
struct VertexOutput {float4 position:SV_Position;float2 uv:TEXCOORD0;float3 cutout:TEXCOORD1;float viewDepth:TEXCOORD2;};
[shader("vertex")]
VertexOutput vertexMain(VertexInput input,uint instance:SV_InstanceID) {
    VertexOutput output;const float3 world=InstancePosition(input.position,instance);
    const float3 view=ToView(world-cameraPositionAndAspect.xyz);
    output.position=ProjectView(view);output.viewDepth=view.z;output.uv=input.uv;
    output.cutout=float3(materialEmissiveAndMode.w,materialCutoff.x,input.baseColor.a);return output;
}
[shader("fragment")]
float fragmentMain(VertexOutput input):SV_Target0 {
    if(input.cutout.x>.5&&input.cutout.x<1.5)clip(baseMap.Sample(materialSampler,input.uv).a*input.cutout.z-input.cutout.y);
    return input.viewDepth;
}
