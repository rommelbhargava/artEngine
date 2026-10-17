struct VertexInput {
    float3 position : POSITION;
    float3 normal : NORMAL;
};
struct VertexOutput {
    float4 position : SV_Position;
    float3 normal : NORMAL;
};
[shader("vertex")]
VertexOutput vertexMain(VertexInput input) {
    VertexOutput output;
    output.position = float4(input.position, 1.0);
    output.normal = input.normal;
    return output;
}
[shader("fragment")]
float4 fragmentMain(VertexOutput input) : SV_Target0 {
    float3 normal = normalize(input.normal);
    float3 lightDirection = normalize(float3(0.35, 0.80, 0.45));
    float diffuse = max(dot(normal, lightDirection), 0.0);
    float3 ambient = float3(0.16, 0.19, 0.24);
    float3 warmStone = float3(0.78, 0.52, 0.29);
    return float4(ambient + warmStone * diffuse, 1.0);
}
