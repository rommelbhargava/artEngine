#include "thin_material.slang"
// Shared alpha-aware inline DXR traversal for surface and volume lighting.
RaytracingAccelerationStructure rayScene : register(t1);
ByteAddressBuffer rayVertices : register(t2);
StructuredBuffer<uint> rayIndices : register(t3);
struct RayMaterial {uint4 info,maps;float4 factors,emissive;ThinMaterial thin;};
StructuredBuffer<RayMaterial> rayMaterials : register(t4);
struct RayInstance {float4 w0,w1,w2,n0,n1,n2;};
StructuredBuffer<RayInstance> rayInstances : register(t6);
StructuredBuffer<uint2> rayMapping : register(t7);
Texture2D<float4> rayTextures[1024] : register(t16);
SamplerState raySampler : register(s0);
struct RayVertex {float3 p,n;float4 color;float2 uv;};
RayVertex RayLoadVertex(uint index,uint stride) {
    uint offset=index*stride;RayVertex v;
    v.p=asfloat(rayVertices.Load3(offset));v.n=asfloat(rayVertices.Load3(offset+12));
    v.color=asfloat(rayVertices.Load4(offset+24));v.uv=asfloat(rayVertices.Load2(offset+40));return v;
}
float4 RayTexture(uint index,float2 uv,float lod) {
    return rayTextures[NonUniformResourceIndex(index)].SampleLevel(raySampler,uv,lod);
}
ThinMaterial RaySampleThin(RayMaterial m,float2 uv,float lod) {
    ThinMaterial thin=m.thin;
    if(thin.transmission.w>0){thin.transmission.rgb*=RayTexture(asuint(thin.options.y),uv,lod).rgb;
        thin.transmission.w*=RayTexture(asuint(thin.options.z),uv,lod).a;}
    return thin;
}
bool RayAccept(uint id,uint triangle,float2 bary,uint stride) {
    RayMaterial material=rayMaterials[rayMapping[id].x];
    if(material.info.y==0)return true;
    uint first=material.info.x+triangle*3;
    RayVertex a=RayLoadVertex(rayIndices[first],stride),b=RayLoadVertex(rayIndices[first+1],stride),c=RayLoadVertex(rayIndices[first+2],stride);
    float3 w=float3(1-bary.x-bary.y,bary);
    float2 uv=a.uv*w.x+b.uv*w.y+c.uv*w.z;
    float alpha=(a.color.a*w.x+b.color.a*w.y+c.color.a*w.z)*RayTexture(material.maps.x,uv,0).a;
    return alpha>=material.factors.w;
}
struct RayHit {bool found;float t;uint instance,triangle;float2 bary;};
RayHit TraceScene(float3 origin,float3 direction,float tmin,float tmax,uint stride,bool anyHit) {
    RayDesc ray;ray.Origin=origin;ray.Direction=direction;ray.TMin=tmin;ray.TMax=max(tmax,tmin);
    RayQuery<RAY_FLAG_SKIP_PROCEDURAL_PRIMITIVES> query;
    query.TraceRayInline(rayScene,anyHit?RAY_FLAG_ACCEPT_FIRST_HIT_AND_END_SEARCH:0,255,ray);
    while(query.Proceed()) {
        if(query.CandidateType()==CANDIDATE_NON_OPAQUE_TRIANGLE&&
           RayAccept(query.CandidateInstanceID(),query.CandidatePrimitiveIndex(),query.CandidateTriangleBarycentrics(),stride))
            query.CommitNonOpaqueTriangleHit();
    }
    RayHit hit;hit.found=query.CommittedStatus()==COMMITTED_TRIANGLE_HIT;
    hit.t=0;hit.instance=0;hit.triangle=0;hit.bary=0;
    if(hit.found){hit.t=query.CommittedRayT();hit.instance=query.CommittedInstanceID();hit.triangle=query.CommittedPrimitiveIndex();hit.bary=query.CommittedTriangleBarycentrics();}
    return hit;
}
// Select the alpha-tested hit closest to the raster depth, not merely the
// nearest ray hit. Back-facing triangles can exist in front of a raster surface.
RayHit TraceRasterSurface(float3 origin,float3 direction,float target,float tolerance,float nearPlane,uint stride) {
    RayDesc ray;ray.Origin=origin;ray.Direction=direction;
    ray.TMin=max(nearPlane,target-tolerance);ray.TMax=target+tolerance;
    RayQuery<RAY_FLAG_SKIP_PROCEDURAL_PRIMITIVES|RAY_FLAG_FORCE_NON_OPAQUE> q;
    q.TraceRayInline(rayScene,0,255,ray);
    RayHit hit;hit.found=false;hit.t=0;hit.instance=0;hit.triangle=0;hit.bary=0;
    float best=tolerance;
    while(q.Proceed())if(q.CandidateType()==CANDIDATE_NON_OPAQUE_TRIANGLE){
        float t=q.CandidateTriangleRayT(),error=abs(t-target);
        if(error<=best&&RayAccept(q.CandidateInstanceID(),q.CandidatePrimitiveIndex(),q.CandidateTriangleBarycentrics(),stride)){
            best=error;hit.found=true;hit.t=t;hit.instance=q.CandidateInstanceID();
            hit.triangle=q.CandidatePrimitiveIndex();hit.bary=q.CandidateTriangleBarycentrics();}
    }
    return hit;
}
float RayVisibility(float3 world,float3 light,float bias,float distance,uint stride) {
    return TraceScene(world,light,bias,distance,stride,true).found?0:1;
}
struct RaySurface {float3 n,geometric,base,emissive;float metallic,roughness;bool unlit;ThinMaterial thin;};
float3 RayTransform(float3 p,RayInstance i) {return float3(dot(i.w0.xyz,p),dot(i.w1.xyz,p),dot(i.w2.xyz,p));}
RaySurface RayEvaluate(RayHit hit,float3 incoming,uint stride,float lod) {
    uint2 map=rayMapping[hit.instance];RayMaterial m=rayMaterials[map.x];RayInstance instance=rayInstances[map.y];
    uint first=m.info.x+hit.triangle*3;
    RayVertex a=RayLoadVertex(rayIndices[first],stride),b=RayLoadVertex(rayIndices[first+1],stride),c=RayLoadVertex(rayIndices[first+2],stride);
    float3 weights=float3(1-hit.bary.x-hit.bary.y,hit.bary);
    float2 uv=a.uv*weights.x+b.uv*weights.y+c.uv*weights.z;
    float3 normal=a.n*weights.x+b.n*weights.y+c.n*weights.z;
    RaySurface s;s.thin=RaySampleThin(m,uv,lod);
    s.n=normalize(float3(dot(instance.n0.xyz,normal),dot(instance.n1.xyz,normal),dot(instance.n2.xyz,normal)));
    float3 e1=RayTransform(b.p-a.p,instance),e2=RayTransform(c.p-a.p,instance);
    s.geometric=normalize(cross(e1,e2));if(dot(s.geometric,incoming)>0)s.geometric=-s.geometric;
    if(dot(s.n,incoming)>0)s.n=-s.n;
    float2 t1=b.uv-a.uv,t2=c.uv-a.uv;float determinant=t1.x*t2.y-t1.y*t2.x;
    if(abs(determinant)>1e-8) {
        float3 tangent=(e1*t2.y-e2*t1.y)/determinant,bitangent=(-e1*t2.x+e2*t1.x)/determinant;
        tangent-=s.n*dot(tangent,s.n);
        if(dot(tangent,tangent)>1e-16) {
            tangent=normalize(tangent);float signB=dot(cross(s.n,tangent),bitangent)<0?-1:1;
            float3 mapNormal=RayTexture(m.maps.z,uv,lod).xyz*2-1;mapNormal.xy*=m.factors.z;
            s.n=normalize(tangent*mapNormal.x+cross(s.n,tangent)*signB*mapNormal.y+s.n*mapNormal.z);
        }
    }
    s.base=RayTexture(m.maps.x,uv,lod).rgb*(a.color.rgb*weights.x+b.color.rgb*weights.y+c.color.rgb*weights.z);
    float4 mr=RayTexture(m.maps.y,uv,lod);s.metallic=saturate(m.factors.x*mr.b);s.roughness=clamp(m.factors.y*mr.g,.045,1);
    s.emissive=RayTexture(m.maps.w,uv,lod).rgb*m.emissive.rgb;s.unlit=m.info.z!=0;return s;
}
float3 RayCookTorrance(float3 n,float3 v,float3 l,float3 base,float metal,float rough,float transmission=0) {
    float3 sum=v+l,h=sum*rsqrt(max(dot(sum,sum),1e-12));float nv=max(dot(n,v),1e-5),nl=saturate(dot(n,l)),nh=saturate(dot(n,h)),vh=saturate(dot(v,h));
    float a=rough*rough,a2=a*a,d=nh*nh*(a2-1)+1;
    float distribution=a2/max(3.14159265*d*d,1e-7);
    float visibility=.5/max(nl*sqrt(nv*nv*(1-a2)+a2)+nv*sqrt(nl*nl*(1-a2)+a2),1e-5);
    float3 f0=lerp(float3(.04),base,metal),f=f0+(1-f0)*pow(1-vh,5);
    return ((1-f)*(1-metal)*(1-transmission)*base/3.14159265+distribution*visibility*f)*nl;
}

// Shadow transmittance through tagged thin sheets. Opaque metallic support ribs
// still block sunlight, even when they share the canopy's texture/material.
float ThinSunVisibility(float3 world,float3 light,float bias,float distance,uint stride,uint sourceInstance) {
    RayDesc ray;ray.Origin=world;ray.Direction=light;ray.TMin=bias;ray.TMax=distance;
    RayQuery<RAY_FLAG_SKIP_PROCEDURAL_PRIMITIVES|RAY_FLAG_FORCE_NON_OPAQUE> q;
    q.TraceRayInline(rayScene,0,255,ray);float visibility=1;
    while(q.Proceed())if(q.CandidateType()==CANDIDATE_NON_OPAQUE_TRIANGLE){
        uint id=q.CandidateInstanceID(),tri=q.CandidatePrimitiveIndex();float2 bary=q.CandidateTriangleBarycentrics();
        if(!RayAccept(id,tri,bary,stride))continue;
        RayMaterial m=rayMaterials[rayMapping[id].x];
        uint first=m.info.x+tri*3;float3 w=float3(1-bary.x-bary.y,bary);
        RayVertex a=RayLoadVertex(rayIndices[first],stride),b=RayLoadVertex(rayIndices[first+1],stride),c=RayLoadVertex(rayIndices[first+2],stride);
        float2 uv=a.uv*w.x+b.uv*w.y+c.uv*w.z;
        float metal=m.factors.x*RayTexture(m.maps.y,uv,0).b;
        float transmitted=ThinFactor(RaySampleThin(m,uv,0),metal);
        // Only suppress a near-origin hit, not every leaf in the source instance.
        if((id==sourceInstance||sourceInstance==0xffffffffu)&&q.CandidateTriangleRayT()<2*bias&&transmitted>0)continue;
        visibility*=transmitted;
        if(visibility<.001){visibility=0;break;}
    }
    return visibility;
}
