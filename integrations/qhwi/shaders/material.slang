#include "camera.slang"
struct VertexInput {
    float3 position : POSITION;
    float3 normal : NORMAL;
    float4 baseColor : COLOR0;
};
struct VertexOutput {
    float4 position : SV_Position;
    float3 normal : NORMAL;
    float4 baseColor : COLOR0;
};
[shader("vertex")]
VertexOutput vertexMain(VertexInput input) {
    VertexOutput output;
    output.position = ProjectView(ToView(input.position-cameraPositionAndAspect.xyz));
    output.normal = ToView(input.normal);
    output.baseColor = input.baseColor;
    return output;
}
float EncodeSrgb(float value) {
    return value <= 0.0031308 ? 12.92 * value : 1.055 * pow(value, 1.0 / 2.4) - 0.055;
}
[shader("fragment")]
float4 fragmentMain(VertexOutput input) : SV_Target0 {
    float3 normal = normalize(input.normal);
    float diffuse = max(dot(normal, normalize(float3(0.35, 0.80, 0.45))), 0.0);
    float3 linearColor = input.baseColor.rgb * (0.18 + 1.5 * diffuse);
    // Reinhard tone mapping followed by linear-to-sRGB encoding for UNORM output.
    float3 mapped = linearColor / (1.0 + linearColor);
    float3 srgb = float3(EncodeSrgb(mapped.r), EncodeSrgb(mapped.g), EncodeSrgb(mapped.b));
    return float4(srgb, 1.0);
}
