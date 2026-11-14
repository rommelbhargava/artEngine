// The production function is exercised directly; SkySphere is needed only by
// the unused solar-disk wrapper in this compute test.
float2 SkySphere(float3 p,float3 ray,float radius) {float b=dot(p,ray),l=length(p);float d=sqrt(max(b*b-(l-radius)*(l+radius),0));return float2(-b-d,-b+d);}
#include "neural_sky.slang"
StructuredBuffer<float4> samples : register(t0);
RWStructuredBuffer<float4> results : register(u0);
[numthreads(64,1,1)]
void computeMain(uint3 thread:SV_DispatchThreadID) {
    uint count,stride;samples.GetDimensions(count,stride);if(thread.x>=count/3)return;
    float4 v=samples[thread.x*3],s=samples[thread.x*3+1];
    results[thread.x]=float4(NeuralSkyDiffuse(v.xyz,s.xyz,v.w),1);
}
