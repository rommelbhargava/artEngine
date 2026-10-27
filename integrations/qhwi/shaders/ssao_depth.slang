#include "camera.slang"
#include "lighting.slang"
#include "instances.slang"
struct VertexInput {float3 position:POSITION;float4 baseColor:COLOR0;float2 uv:TEXCOORD1;};
struct VertexOutput {float4 position:SV_Position;};
[shader("vertex")]
VertexOutput vertexMain(VertexInput input,uint instance:SV_InstanceID) {
    VertexOutput output;const float3 world=InstancePosition(input.position,instance);
    output.position=ProjectView(ToView(world-cameraPositionAndAspect.xyz));return output;
}
