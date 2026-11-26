// Ray-marched single scattering in bounded homogeneous fog volumes.
Texture2D<float> sceneDepth : register(t0);
Texture2D<float> sunShadow : register(t5);
cbuffer FogSettings : register(b0) {
    float4 cameraPositionAndAspect,cameraRight,cameraUp,cameraForward;
    float4 viewport; // width, height, active box count, reserved
};
struct FogBoxData {float4 centerDensity,halfSizeEnabled,color;};
// Fence-protected upload CBV: large lighting data never passes through the
// deferred encoder's fixed 128-byte push-constant packets.
cbuffer VolumeLighting : register(b4) {
    FogBoxData boxes[3];
    float4 shadowRows[12];
    float4 cascadeSplits;
    float4 sunDirectionIntensity;
    float4 shadowOptions; // enable, bias, cascade count, blend fraction
    float4 scattering; // ambient, sun gain, anisotropy, total march steps
    float4 fogExtra; // camera near, volume shadow softness in texels, debug view, reserved
    float4 skyAir; // enable, exposure, Rayleigh scale, Mie scale
    float4 cloudShape; // enable, coverage, density / km, base altitude km
    float4 cloudLayer; // thickness km, frequency / km, wind direction xz
    float4 skyView; // cloud steps, observer altitude km, km/scene unit, time
    float4 cloudQuality; // wind km/sec, max distance km, self shadows, blue-noise jitter
    float4 skyReserved;
    float4 neuralSkyParameters; // model, turbidity, reserved, reserved
};
FogBoxData GetBox(uint i) {return boxes[i];}
#ifdef ART_RAY_QUERY
#include "ray_query.slang"
// Integrate visibility over a volume footprint, rather than projecting sharp
// leaf alpha masks through every march sample. The symmetric world-space kernel
// is deterministic and does not rotate with the camera or frame counter.
float VolumeRayVisibility(float3 world,float footprint) {
    float radius=clamp(fogExtra.y,0,24)*footprint;
    float3 sun=normalize(sunDirectionIntensity.xyz);
    if(radius<=0)return RayVisibility(world,sun,skyReserved.y,skyReserved.z,uint(fogExtra.w));
    float3 tangent=normalize(cross(abs(sun.y)<.99?float3(0,1,0):float3(1,0,0),sun));
    float3 bitangent=cross(sun,tangent);
    float visibility=0;
    for(int y=-1;y<=1;y+=2)for(int x=-1;x<=1;x+=2) {
        float weight=.25;
        visibility+=weight*RayVisibility(world+(tangent*float(x)+bitangent*float(y))*(radius*.70710678),
            sun,skyReserved.y,skyReserved.z,uint(fogExtra.w));
    }
    return visibility;
}
#endif
float Phase(float cosine,float g) {
    g=clamp(g,-.8,.8);
    return (1-g*g)/(12.5663706144*pow(max(1+g*g-2*g*cosine,1e-4),1.5));
}
#include "sky.slang"
float BilinearShadow(float2 texel,int2 tile,float depth) {
    int2 base=int2(floor(texel));float2 fraction=frac(texel);
    float visibility=0;
    for(int y=0;y<2;++y)for(int x=0;x<2;++x) {
        int2 tap=clamp(base+int2(x,y),int2(0),int2(2047))+tile;
        float weight=(x!=0?fraction.x:1-fraction.x)*(y!=0?fraction.y:1-fraction.y);
        visibility+=(depth<=sunShadow.Load(int3(tap,0))?1:0)*weight;
    }
    return visibility;
}
float ShadowTap(uint cascade,float3 world) {
    float4 p=float4(world,1);
    uint row=cascade*3;
    float3 projected=float3(dot(shadowRows[row],p),dot(shadowRows[row+1],p),dot(shadowRows[row+2],p));
    if(any(abs(projected.xy)>1)||projected.z<=0||projected.z>=1)return 1;
    float2 texel=(projected.xy*float2(.5,-.5)+.5)*2048-.5;
    int2 tile=shadowOptions.z>1?int2(cascade%2,cascade/2)*2048:int2(0);
    float depth=projected.z-shadowOptions.y;
    float radius=clamp(fogExtra.y,0,24);
    if(radius<=0)return BilinearShadow(texel,tile,depth);
    // Volume lighting needs a wider footprint than a sharp surface shadow.
    // Gaussian-weighted bilinear comparisons avoid leaf-mask/grid stamping
    // without blurring density, scene color, or across atlas tile boundaries.
    float visibility=0;
    for(int y=-1;y<=1;y+=2)for(int x=-1;x<=1;x+=2) {
        float weight=.25;
        visibility+=BilinearShadow(texel+float2(x,y)*radius,tile,depth)*weight;
    }
    return visibility;
}
float SunVisibility(float3 world,float viewDepth) {
    if(shadowOptions.x<.5)return 1;
    if(shadowOptions.z<2)return ShadowTap(0,world);
    if(viewDepth>cascadeSplits.w)return 1;
    uint c=min(uint(viewDepth>cascadeSplits.x)+uint(viewDepth>cascadeSplits.y)+uint(viewDepth>cascadeSplits.z),3u);
    float visibility=ShadowTap(c,world);
    float lo=c==0?fogExtra.x:cascadeSplits[max(int(c)-1,0)];
    float width=(cascadeSplits[c]-lo)*shadowOptions.w;
    if(c<3&&width>0&&viewDepth>cascadeSplits[c]-width)
        visibility=lerp(visibility,ShadowTap(c+1,world),smoothstep(cascadeSplits[c]-width,cascadeSplits[c],viewDepth));
    if(c==3&&width>0)visibility=lerp(visibility,1,smoothstep(cascadeSplits.w-width,cascadeSplits.w,viewDepth));
    return visibility;
}
[shader("vertex")]
float4 vertexMain(uint id:SV_VertexID):SV_Position {
    float2 uv=float2((id<<1)&2,id&2);
    return float4(uv*float2(2,-2)+float2(-1,1),0,1);
}
float2 Interval(float3 origin,float3 ray,float3 center,float3 halfSize,float end) {
    float lo=0,hi=end;
    for(uint axis=0;axis<3;++axis) {
        float relative=origin[axis]-center[axis];
        if(abs(ray[axis])<1e-8){if(abs(relative)>halfSize[axis])return 0;}
        else {
            float a=(-halfSize[axis]-relative)/ray[axis],b=(halfSize[axis]-relative)/ray[axis];
            lo=max(lo,min(a,b));hi=min(hi,max(a,b));
        }
    }
    return hi>lo?float2(lo,hi):float2(0);
}
[shader("pixel")]
float4 fragmentMain(float4 pixel:SV_Position):SV_Target {
    float2 renderSize=viewport.w>.5?ceil(viewport.xy*.5):viewport.xy;
    float2 uv=pixel.xy/renderSize;
    float2 ndc=uv*2-1;
    float3 viewRay=normalize(float3(ndc.x*.75*cameraPositionAndAspect.w,-ndc.y*.75,1));
    float3 ray=cameraRight.xyz*viewRay.x+cameraUp.xyz*viewRay.y+cameraForward.xyz*viewRay.z;
    float sceneZ=sceneDepth.Load(int3(clamp(int2(uv*viewport.xy),int2(0),int2(viewport.xy)-1),0));
    float end=sceneZ/viewRay.z;
    uint debug=uint(clamp(fogExtra.z,0,2));
    float4 sky=debug==0&&viewport.w<1.5?SkyLayer(ray,end,sceneZ>=19.999,pixel.xy):float4(0);
    float2 spans[3];float boundaries[6];
    for(uint i=0;i<3;++i) {
        spans[i]=0;
        FogBoxData box=GetBox(i);
        if(i<uint(viewport.z)&&box.halfSizeEnabled.w>.5&&box.centerDensity.w>0)
            spans[i]=Interval(cameraPositionAndAspect.xyz,ray,box.centerDensity.xyz,box.halfSizeEnabled.xyz,end);
        boundaries[i*2]=spans[i].x;boundaries[i*2+1]=spans[i].y;
    }
    // Split at every boundary: overlapping volumes mix by extinction, independent
    // of placement order, including when the camera is inside a box.
    for(uint i=0;i<5;++i)for(uint j=0;j<5-i;++j)if(boundaries[j]>boundaries[j+1]) {
        float temp=boundaries[j];boundaries[j]=boundaries[j+1];boundaries[j+1]=temp;
    }
    float totalLength=0;
    for(uint i=1;i<6;++i) {
        float mid=(boundaries[i-1]+boundaries[i])*.5;bool occupied=false;
        for(uint b=0;b<3;++b)occupied=occupied||(mid>spans[b].x&&mid<spans[b].y);
        if(occupied)totalLength+=boundaries[i]-boundaries[i-1];
    }
    if(totalLength<=0)return debug==0?sky:float4(debug==2?float3(1):float3(0),1);
    float phase=Phase(dot(ray,sunDirectionIntensity.xyz),scattering.z);
    float transmittance=1;float3 source=0;
    for(uint segment=1;segment<6;++segment) {
        float a=boundaries[segment-1],b=boundaries[segment],mid=(a+b)*.5;
        float extinction=0;float3 weightedColor=0;float filterExtent=0;
        for(uint i=0;i<3;++i)if(mid>spans[i].x&&mid<spans[i].y) {
            FogBoxData box=GetBox(i);
            float density=box.centerDensity.w;
            extinction+=density;weightedColor+=box.color.rgb*density;
            filterExtent+=min(box.halfSizeEnabled.x,min(box.halfSizeEnabled.y,box.halfSizeEnabled.z))*density;
        }
        if(extinction>0) {
            // Allocate work only to occupied intervals, keeping thin boxes and
            // overlapping volumes from disappearing between global ray steps.
            uint steps=uint(clamp(ceil(scattering.w*(b-a)/totalLength),1,128));
            float ds=(b-a)/steps;
            float stepT=exp(-extinction*ds);
#ifdef ART_RAY_QUERY
            bool useRayShadow=skyReserved.x>.5;
            uint stride=uint(clamp(skyReserved.w,1,16)),blockStart=0,blockEnd=0;
            // Use box dimensions, not camera-dependent ray segment length, for
            // the world-space filter width. Overlaps mix by extinction.
            float footprint=(filterExtent/extinction)*float(stride)/max(scattering.w,1);
            float startVisibility=1,endVisibility=1;
            if(useRayShadow&&debug!=2&&scattering.y>0)
                endVisibility=VolumeRayVisibility(cameraPositionAndAspect.xyz+ray*(a+.5*ds),footprint);
#endif
            for(uint step=0;step<steps;++step) {
                float distance=a+(float(step)+.5)*ds;
                float3 world=cameraPositionAndAspect.xyz+ray*distance;
                float visibility=1;
#ifdef ART_RAY_QUERY
                if(useRayShadow&&debug!=2&&scattering.y>0) {
                    if(step%stride==0) {
                        startVisibility=endVisibility;blockStart=step;blockEnd=min(step+stride,steps-1);
                        endVisibility=blockEnd>step?VolumeRayVisibility(cameraPositionAndAspect.xyz+ray*(a+(float(blockEnd)+.5)*ds),footprint):startVisibility;
                    }
                    visibility=lerp(startVisibility,endVisibility,float(step-blockStart)/max(1.f,float(blockEnd-blockStart)));
                } else
#endif
                visibility=scattering.y>0&&debug!=2?SunVisibility(world,distance*viewRay.z):1;
                float light=max(scattering.x,0)+sunDirectionIntensity.w*max(scattering.y,0)*phase*visibility;
                source+=transmittance*(1-stepT)*(weightedColor/extinction)*light;
                transmittance*=stepT;
            }
        }
    }
    if(debug==1)return float4(source,1);
    if(debug==2)return float4(transmittance.xxx,1);
    return float4(source+transmittance*sky.rgb,1-transmittance*(1-sky.a));
}
