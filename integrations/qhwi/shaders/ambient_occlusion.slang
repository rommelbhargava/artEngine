<<<<<<< HEAD
// Shared positive view-Z reconstruction and the separate SSAO fallback.
// GTAO is exclusively the original Intel XeGTAO compute pipeline.
=======
// Shared positive view-Z from the camera depth prepass. No temporal history.
>>>>>>> 0b7307c (Implement shared-depth SSAO and GTAO with GPU readback validation)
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
<<<<<<< HEAD
float2 AoTexelCenter(float2 uv) {
    uint w,h;sceneLinearDepth.GetDimensions(w,h);
    return (floor(uv*float2(w,h))+.5)/float2(w,h);
}
float AoRotation(float3 p) {
    uint w,h;sceneLinearDepth.GetDimensions(w,h);
    const float2 pixel=floor(AoProject(p)*float2(w,h));
    return frac(52.9829189*frac(dot(pixel,float2(.06711056,.00583715))));
}
float3 AoNormal(float2 uv) {
    uint w,h;sceneLinearDepth.GetDimensions(w,h);const float2 texel=1.f/float2(w,h);
    const float3 p=AoReconstruct(uv,AoDepth(uv));
    const float3 left=p-AoReconstruct(uv-float2(texel.x,0),AoDepth(uv-float2(texel.x,0)));
    const float3 right=AoReconstruct(uv+float2(texel.x,0),AoDepth(uv+float2(texel.x,0)))-p;
    const float3 up=p-AoReconstruct(uv-float2(0,texel.y),AoDepth(uv-float2(0,texel.y)));
    const float3 down=AoReconstruct(uv+float2(0,texel.y),AoDepth(uv+float2(0,texel.y)))-p;
    const float3 dx=abs(left.z)<abs(right.z)?left:right,dy=abs(up.z)<abs(down.z)?up:down;
    const float3 normal=cross(dx,dy);
    if(dot(normal,normal)<1e-16)return normalize(-p);
    return normalize(normal)*(dot(normal,-p)<0?-1.f:1.f);
}
=======
>>>>>>> 0b7307c (Implement shared-depth SSAO and GTAO with GPU readback validation)
float SsaoVisibility(float3 p,float3 n) {
    const float radius=aoSettings.y,bias=max(radius*.025,1e-5);
    const float3 tangent=normalize(cross(abs(n.z)<.9?float3(0,0,1):float3(0,1,0),n));
    const float3 bitangent=cross(n,tangent);
    float blocked=0;
<<<<<<< HEAD
    // A spatial rotation breaks coherent sample bands without temporal flicker.
    const float rotation=AoRotation(p)*6.2831853;
    [loop]for(uint i=0;i<32;++i) {
        const float u=(float(i)+.5)/32,angle=float(i)*2.39996323+rotation;
        const float3 direction=tangent*(cos(angle)*sqrt(u))+bitangent*(sin(angle)*sqrt(u))+n*sqrt(1-u);
        const float3 sample=p+direction*radius;
        const float2 uv=AoProject(sample);
        if(sample.z<=0||!AoInside(uv))continue;
        const float2 center=AoTexelCenter(uv);
        const float depth=AoDepth(center);
        const float3 surface=AoReconstruct(center,depth);
        // Ignore samples under the receiver's tangent plane (self occlusion).
        if(dot(surface-p,n)<=bias)continue;
        const float range=1-smoothstep(radius*.5,radius,abs(depth-p.z));
        blocked+=(depth<sample.z-bias?1.f:0.f)*range;
    }
    return saturate(1-blocked/32);
}
float ScreenSpaceVisibility(float3 position,float3 normal) {
    if(aoSettings.x<.5||aoSettings.z<=0)return 1;
    const float visibility=SsaoVisibility(position,normal);
=======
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
>>>>>>> 0b7307c (Implement shared-depth SSAO and GTAO with GPU readback validation)
    return saturate(1-(1-visibility)*aoSettings.z);
}
