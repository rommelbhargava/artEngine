// This layout extends the four camera root-constant vectors.
cbuffer Lighting : register(b1) {
    float4 shadowRight;
    float4 shadowUp;
    float4 shadowDepth;
    float4 sunDirectionAndIntensity;
    float4 raySettings; // effective RT sun shadows, reflections, reflection gain, reserved
};
float3 ShadowProject(float3 world) {
    float4 p=float4(world,1);
    return float3(dot(shadowRight,p),dot(shadowUp,p),dot(shadowDepth,p));
}
