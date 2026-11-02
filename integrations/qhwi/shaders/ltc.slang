// Heitz, Dupuy, Hill, Neubelt: Real-Time Polygonal-Light Shading with LTCs,
// SIGGRAPH 2016. Fit data/citation/license: THIRD_PARTY_NOTICES.md.
// Existing t8 SRV: records 0..63 lights, 64..4159 LTC matrix + amplitude.
void LtcLookup(float roughness,float nv,out float4 matrix,out float4 amplitude) {
    const float2 p=float2(roughness,sqrt(saturate(1-nv)))*63;
    const uint2 index=uint2(p);const float2 f=frac(p);
    matrix=0;amplitude=0;
    [unroll]for(uint y=0;y<2;++y)[unroll]for(uint x=0;x<2;++x){
        uint2 cell=min(index+uint2(x,y),uint2(63));
        const LocalLightData data=localLights[64+cell.y*64+cell.x];
        const float weight=(x!=0?f.x:1-f.x)*(y!=0?f.y:1-f.y);
        matrix+=data.positionRange*weight;amplitude+=data.colorIntensity*weight;
    }
}
float3 LtcUnit(float3 v){return v*rsqrt(max(dot(v,v),1e-24));}
float LtcPolygon(float3 corners[4],float3 n,float3 tangent,float3 bitangent,float4 t) {
    float3 p[4],clipped[8];
    [unroll]for(uint i=0;i<4;++i){float3 v=float3(dot(corners[i],tangent),dot(corners[i],bitangent),dot(corners[i],n));p[i]=float3(t.x*v.x+t.z*v.z,v.y,t.y*v.x+t.w*v.z);}
    uint count=0;
    [unroll]for(uint i=0;i<4;++i){float3 a=p[i],b=p[(i+1)%4];bool inside=a.z>0,next=b.z>0;
        if(inside)clipped[count++]=a;
        if(inside!=next)clipped[count++]=lerp(a,b,a.z/(a.z-b.z));
    }
    if(count<3)return 0;
    float sum=0;
    [loop]for(uint i=0;i<count;++i){float3 a=LtcUnit(clipped[i]),b=LtcUnit(clipped[(i+1)%count]),c=cross(a,b);float lengthC=length(c);sum+=c.z*atan2(lengthC,clamp(dot(a,b),-1.0,1.0))/max(lengthC,1e-8);}
    return abs(sum)/6.28318530718;
}
float3 RectangleLighting(LocalLightData light,float3 position,float3 n,float3 v,float3 base,float metallic,float roughness) {
    const float3 worldPosition=ToWorld(position)+cameraPositionAndAspect.xyz;
    const float3 worldDelta=light.positionRange.xyz-worldPosition;
    // The camera view basis has reflected handedness: test emission in world space.
    if(dot(cross(light.directionOuter.xyz,light.coneTypeMinimum.xyz),worldDelta)>=0)return 0;
    const float3 u=ToView(light.directionOuter.xyz),w=ToView(light.coneTypeMinimum.xyz),c=ToView(worldDelta);
    const float range=light.positionRange.w-sqrt(dot(u,u)+dot(w,w));
    const float ratio=dot(c,c)/(range*range);if(ratio>=1)return 0;
    const float fade=saturate(1-ratio*ratio);
    const float nv=max(saturate(dot(n,v)),1e-4);
    float3 tangent=v-n*nv;
    if(dot(tangent,tangent)<1e-8)tangent=cross(abs(n.z)<.99?float3(0,0,1):float3(0,1,0),n);
    tangent=LtcUnit(tangent);const float3 bitangent=cross(n,tangent);
    float3 corners[4]={c-u-w,c+u-w,c+u+w,c-u+w};
    float4 matrix,amplitude;LtcLookup(roughness,nv,matrix,amplitude);
    const float diffuse=LtcPolygon(corners,n,tangent,bitangent,float4(1,0,0,1));
    const float specular=LtcPolygon(corners,n,tangent,bitangent,matrix);
    const float3 f0=lerp(float3(.04),base,metallic);
    return light.colorIntensity.rgb*(light.colorIntensity.w*fade*fade)*
        ((base*(1-thinMaterials[0].transmission.w)*diffuse+ThinColor(thinMaterials[0])*thinMaterials[0].transmission.w*LtcPolygon(corners,-n,tangent,-bitangent,float4(1,0,0,1)))*(1-metallic)*(1-f0)+(f0*amplitude.x+(1-f0)*amplitude.y)*specular);
}
