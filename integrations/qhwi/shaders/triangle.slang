struct VertexInput { float3 position : POSITION; };
struct VertexOutput { float4 position : SV_Position; };
[shader("vertex")]
VertexOutput vertexMain(VertexInput input) {
    VertexOutput output;
    output.position = float4(input.position, 1.0);
    return output;
}
[shader("fragment")]
float4 fragmentMain() : SV_Target0 { return float4(0.95, 0.18, 0.08, 1.0); }
