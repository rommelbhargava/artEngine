// Compute deformation of shared mesh-local tree geometry. Root vertices and
// all non-tree geometry stay fixed. Every material primitive uses the full tree
// root/height, so trunk and canopy cannot separate at material boundaries.
struct RestVertex {float4 position;float4 normal;uint4 address;};
StructuredBuffer<RestVertex> restVertices : register(t0);
RWStructuredBuffer<float> vertices : register(u0);
cbuffer Wind : register(b0) {float4 motion;uint4 layout;}; // time,strength,dir.x,dir.z; count,float stride
[shader("compute")]
[numthreads(64,1,1)]
void computeMain(uint3 thread:SV_DispatchThreadID) {
    uint index=thread.x+thread.y*layout.z;
    if(index>=layout.x)return;
    RestVertex v=restVertices[index];float3 p=v.position.xyz,n=v.normal.xyz;
    if(motion.y>0) {
        float h=max(v.normal.w,1e-8),q=saturate((p.y-v.position.w)/h);
        float phase=motion.x+asfloat(v.address.y);
        float wave=.75*sin(phase)+.25*sin(phase*2.31+.7);
        float2 bend=motion.zw*(motion.y*wave);
        p.xz+=bend*(h*q*q);
        // Inverse transpose of the analytic height-bend Jacobian.
        n.y-=dot(n.xz,bend*(2*q));n=normalize(n);
    }
    uint offset=v.address.x*layout.y;
    vertices[offset]=p.x;vertices[offset+1]=p.y;vertices[offset+2]=p.z;
    vertices[offset+3]=n.x;vertices[offset+4]=n.y;vertices[offset+5]=n.z;
}
