// Shared positive view-Z from the camera depth prepass. No temporal history.
Texture2D<float> sceneLinearDepth : register(t13);
float2 AoProject(float3 p) {
    return float2(p.x/(.75*cameraPositionAndAspect.w*p.z),-p.y/(.75*p.z))*.5+.5;
}
float3 AoReconstruct(float2 uv,float depth) {
    return float3((uv.x*2-1)*.75*cameraPositionAndAspect.w,(1-uv.y*2)*.75,1)*depth;
}
float AoDepth(float2 uv) {
    uint w,h;sceneLinearDepth.GetDimensions(w,h);
    return sceneLinearDepth.Load(int3(clamp(int2(uv*float2(w,h)),int2(0),int2(w-1,h-1)),0));
}
bool AoInside(float2 uv) {return all(uv>0)&&all(uv<1);}
float SsaoVisibility(float3 p,float3 n) {
    const float radius=aoSettings.y,bias=max(radius*.025,1e-5);
    const float3 tangent=normalize(cross(abs(n.z)<.9?float3(0,0,1):float3(0,1,0),n));
    const float3 bitangent=cross(n,tangent);
    float blocked=0;
    // Fixed cosine-weighted hemisphere: deterministic captures and stable motion.
    [loop]for(uint i=0;i<24;++i) {
        const float u=(float(i)+.5)/24,angle=float(i)*2.39996323;
        const float3 direction=tangent*(cos(angle)*sqrt(u))+bitangent*(sin(angle)*sqrt(u))+n*sqrt(1-u);
        const float3 sample=p+direction*radius*(.15+.85*u*u);
        const float2 uv=AoProject(sample);
        if(sample.z<=0||!AoInside(uv))continue;
        const float depth=AoDepth(uv);
        const float range=1-smoothstep(radius*.5,radius,abs(depth-p.z));
        blocked+=(depth<sample.z-bias?1.f:0.f)*range;
    }
    return saturate(1-blocked/24);
}
// Cosine-weighted arc integral for one side of a view-aligned GTAO slice.
float AoArc(float horizon,float normalAngle) {
    return (cos(normalAngle)+2*horizon*sin(normalAngle)-cos(2*horizon-normalAngle))*.25;
}
float GtaoVisibility(float3 center,float3 normal) {
    const float radius=aoSettings.y,bias=max(radius*.02,1e-5);
    const float3 p=center+normal*bias,view=normalize(-p);
    const float2 centerUv=AoProject(p);
    float visibility=0;
    [loop]for(uint slice=0;slice<4;++slice) {
        const float angle=(float(slice)+.5)*3.14159265/4;
        const float2 direction=float2(cos(angle),sin(angle));
        const float3 sliceDir=float3(direction,0);
        const float3 axis=normalize(cross(sliceDir,view));
        const float3 ortho=normalize(cross(view,axis));
        const float3 projected=normal-axis*dot(normal,axis);
        const float normalAngle=atan2(dot(projected,ortho),dot(projected,view));
        const float2 low=cos(float2(normalAngle+1.57079633,normalAngle-1.57079633));
        float2 horizon=low;
        const float2 radiusUv=float2(radius/(1.5*cameraPositionAndAspect.w*p.z),radius/(1.5*p.z));
        [loop]for(uint step=0;step<6;++step) {
            const float t=(float(step)+.75)/6;
            [unroll]for(uint side=0;side<2;++side) {
                const float signSide=side==0?1.f:-1.f;
                const float2 uv=centerUv+direction*float2(1,-1)*radiusUv*(t*t)*signSide;
                if(!AoInside(uv))continue;
                const float depth=AoDepth(uv);
                if(depth>=19.999)continue;
                const float3 delta=AoReconstruct(uv,depth)-p;
                const float distance=length(delta);
                if(distance<=bias)continue;
                const float weight=1-smoothstep(radius*.5,radius,distance);
                const float candidate=lerp(low[side],dot(delta/distance,view),weight);
                horizon[side]=max(horizon[side],candidate);
            }
        }
        const float h0=-acos(clamp(horizon.y,-1,1)),h1=acos(clamp(horizon.x,-1,1));
        const float b0=-acos(clamp(low.y,-1,1)),b1=acos(clamp(low.x,-1,1));
        const float baseline=AoArc(b0,normalAngle)+AoArc(b1,normalAngle);
        visibility+=baseline>1e-5?saturate((AoArc(h0,normalAngle)+AoArc(h1,normalAngle))/baseline):1;
    }
    return visibility*.25;
}
float ScreenSpaceVisibility(float3 position,float3 normal) {
    if(aoSettings.x<.5||aoSettings.z<=0)return 1;
    const float visibility=aoSettings.x<1.5?SsaoVisibility(position,normal):GtaoVisibility(position,normal);
    return saturate(1-(1-visibility)*aoSettings.z);
}
