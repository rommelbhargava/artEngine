#include "camera.slang"
#include "clusters.slang"
RWStructuredBuffer<uint> clusterLists : register(u0);
[shader("compute")]
[numthreads(64,1,1)]
void computeMain(uint3 thread : SV_DispatchThreadID) {
    const uint3 shape=uint3(clusterShape.xyz);
    if(thread.x>=shape.x*shape.y*shape.z)return;
    uint3 cell;
    cell.x=thread.x%shape.x;cell.y=(thread.x/shape.x)%shape.y;cell.z=thread.x/(shape.x*shape.y);
    const float lo=clusterViewport.z*pow(clusterViewport.w/clusterViewport.z,float(cell.z)/shape.z);
    const float hi=clusterViewport.z*pow(clusterViewport.w/clusterViewport.z,float(cell.z+1)/shape.z);
    const float left=(2.f*cell.x/shape.x-1)*.75f*cameraPositionAndAspect.w;
    const float right=(2.f*(cell.x+1)/shape.x-1)*.75f*cameraPositionAndAspect.w;
    const float top=(1-2.f*cell.y/shape.y)*.75f,bottom=(1-2.f*(cell.y+1)/shape.y)*.75f;
    const float3 minimum=float3(min(left*lo,left*hi),min(bottom*lo,bottom*hi),lo);
    const float3 maximum=float3(max(right*lo,right*hi),max(top*lo,top*hi),hi);
    const uint capacity=uint(clusterShape.w),offset=thread.x*(capacity+1);
    uint count=0;
    [loop] for(uint i=0;i<uint(localSettings.x);++i) {
        const LocalLightData light=localLights[i];
        const float3 center=ToView(light.positionRange.xyz-cameraPositionAndAspect.xyz);
        const float3 delta=center-clamp(center,minimum,maximum);
        const float radiusSquared=light.positionRange.w*light.positionRange.w;
        // Spot lights use the containing range sphere. Rectangle radius includes
        // range plus half-diagonal, enclosing every supported emitter point.
        // Conservative false positives
        // are removed by the exact cone test during shading.
        if(dot(delta,delta)<=radiusSquared+1e-5f*max(radiusSquared,hi*hi)) {
            if(count<capacity)clusterLists[offset+1+count]=i;
            ++count;
        }
    }
    clusterLists[offset]=count;
}
