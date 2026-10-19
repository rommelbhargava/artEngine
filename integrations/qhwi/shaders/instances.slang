cbuffer Material : register(b2) {
    float4 materialFactors;
    float4 materialEmissiveAndMode;
    float4 materialCutoff;
};
struct InstanceData {
    float4 world0,world1,world2;
    float4 normal0,normal1,normal2;
};
StructuredBuffer<InstanceData> sceneInstances : register(t6);
StructuredBuffer<uint> visibleInstanceIds : register(t7);
uint ResolveInstanceId(uint index) {
    return visibleInstanceIds[asuint(materialCutoff.y)+index];
}
float3 InstancePosition(float3 position,uint index) {
    index=ResolveInstanceId(index);
    float4 p=float4(position,1);
    return float3(dot(sceneInstances[index].world0,p),dot(sceneInstances[index].world1,p),dot(sceneInstances[index].world2,p));
}
float3 InstanceNormal(float3 normal,uint index) {
    index=ResolveInstanceId(index);
    float4 n=float4(normal,0);
    return normalize(float3(dot(sceneInstances[index].normal0,n),dot(sceneInstances[index].normal1,n),dot(sceneInstances[index].normal2,n)));
}
