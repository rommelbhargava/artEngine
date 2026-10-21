// Neutral transport mirrored by renderer ClusterGrid; no SDK types in renderer.
// Rectangles: half-U in directionOuter.xyz, half-V in coneTypeMinimum.xyz, tag=2 in .w.
struct LocalLightData {float4 positionRange,colorIntensity,directionOuter,coneTypeMinimum;};
StructuredBuffer<LocalLightData> localLights : register(t8);
cbuffer ClusterSettings : register(b3) {
    float4 localSettings; // count, point enable, spot enable, gain
    float4 clusterViewport; // width, height, near, far
    float4 clusterShape;    // columns (0 selects baseline), rows, slices, capacity
    float4 environmentSettings; // IBL gain (0 disables), rotation radians, max specular mip, rectangle enable
    float4 cascadeRows[9]; // cascades 1..3; cascade 0 uses b1
    float4 cascadeSplits;
    float4 cascadeSettings; // count (0 legacy), blend fraction, debug, camera near
    float4 aoSettings; // method (0 off, 1 SSAO, 2 GTAO), radius, strength, debug view
};
uint ClusterIndex(uint3 cell) {
    return (cell.z*uint(clusterShape.y)+cell.y)*uint(clusterShape.x)+cell.x;
}
uint FragmentCluster(float2 pixel,float depth) {
    uint3 cell;
    cell.xy=min(uint2(pixel/clusterViewport.xy*clusterShape.xy),uint2(clusterShape.xy)-1);
    const float slice=log(max(depth,clusterViewport.z)/clusterViewport.z)/log(clusterViewport.w/clusterViewport.z);
    cell.z=min(uint(max(0.f,slice)*clusterShape.z),uint(clusterShape.z)-1);
    return ClusterIndex(cell);
}
