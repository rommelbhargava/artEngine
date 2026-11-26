// Single-scattering atmosphere. Distances are kilometers.
float2 SkySphere(float3 origin,float3 ray,float radius) {
    float lengthOrigin=length(origin),b=dot(origin,ray);
    float c=(lengthOrigin-radius)*(lengthOrigin+radius),d=b*b-c;
    if(d<0)return float2(-1,-1);
    return float2(-b-sqrt(d),-b+sqrt(d));
}
float3 SkyDisplay(float3 radiance) {
    float3 mapped=1-exp(-max(radiance,0)*skyAir.y);
    return lerp(12.92*mapped,1.055*pow(max(mapped,1e-8),1/2.4)-.055,step(.0031308,mapped));
}
float3 SkyAtmosphere(float3 ray) {
    const float ground=6360,outer=6440;
    bool neural=neuralSkyParameters.x>.5;
    float altitude=neural?.1:max(.001,skyView.y+cameraPositionAndAspect.y*skyView.z);
    float3 origin=float3(0,ground+altitude,0);
    float2 shell=SkySphere(origin,ray,outer),earth=SkySphere(origin,ray,ground);
    float begin=max(shell.x,0),end=shell.y;
    bool groundHit=earth.x>0;
    if(groundHit)end=min(end,earth.x);
    if(end<=begin)return 0;
    float3 betaR=float3(.0058,.0135,.0331)*(neural?1:skyAir.z);
    float3 betaM=float3(.021)*(neural?neuralSkyParameters.y*.5:skyAir.w);
    float mu=dot(ray,sunDirectionIntensity.xyz);
    float phaseR=3*(1+mu*mu)/(16*3.14159265),phaseM=Phase(mu,.76);
    float2 optical=0;float3 source=0;float ds=(end-begin)/16;
    for(uint i=0;i<16;++i) {
        float3 p=origin+ray*(begin+(float(i)+.5)*ds);
        float h=max(length(p)-ground,0);
        float2 density=exp(-h/float2(8,1.2));
        float2 tau=optical+density*ds*.5;
        if(SkySphere(p,sunDirectionIntensity.xyz,ground).x<=0) {
            float lightDistance=SkySphere(p,sunDirectionIntensity.xyz,outer).y;
            float2 sunOptical=0;float lightStep=lightDistance/6;
            for(uint l=0;l<6;++l) {
                float3 lightP=p+sunDirectionIntensity.xyz*((float(l)+.5)*lightStep);
                float lightH=max(length(lightP)-ground,0);
                sunOptical+=exp(-lightH/float2(8,1.2))*lightStep;
            }
            float3 transmission=exp(-betaR*(tau.x+sunOptical.x)-betaM*1.1*(tau.y+sunOptical.y));
            source+=transmission*(betaR*density.x*phaseR+betaM*density.y*phaseM)*ds;
        }
        optical+=density*ds;
    }
    float3 viewT=exp(-betaR*optical.x-betaM*1.1*optical.y);
    float3 color=source*20*sunDirectionIntensity.w;
    if(groundHit)color+=float3(.025,.022,.018)*max(sunDirectionIntensity.y,0)*sunDirectionIntensity.w*viewT;
    else color+=viewT*smoothstep(cos(.0055),cos(.0043),mu)*20*sunDirectionIntensity.w;
    return SkyDisplay(color);
}
// 8x8 progressive toroidal farthest-point rank tile. Each prefix is spatially
// dispersed; use the rank as a per-pixel stratified march offset.
static const uint CloudBlueNoiseRanks[64]={
  17,42,5,56,23,36,11,48,
  60,9,30,19,52,1,46,27,
  13,54,21,38,7,44,25,58,
  34,3,50,15,40,29,62,8,
  22,47,10,59,18,33,4,53,
  2,39,24,45,14,57,20,35,
  51,16,61,6,31,41,12,49,
  28,63,32,0,55,26,43,37
};
float CloudBlueNoise(float2 pixel) {
    uint2 p=uint2(pixel)&7;
    return (CloudBlueNoiseRanks[p.y*8+p.x]+.5)/64.0;
}
float CloudHash(float3 p) {
    p=frac(p*.1031);p+=dot(p,p.yzx+33.33);
    return frac((p.x+p.y)*p.z);
}
float CloudNoise(float3 p) {
    float3 cell=floor(p),f=frac(p);f=f*f*(3-2*f);
    return lerp(lerp(lerp(CloudHash(cell),CloudHash(cell+float3(1,0,0)),f.x),
                     lerp(CloudHash(cell+float3(0,1,0)),CloudHash(cell+float3(1,1,0)),f.x),f.y),
                lerp(lerp(CloudHash(cell+float3(0,0,1)),CloudHash(cell+float3(1,0,1)),f.x),
                     lerp(CloudHash(cell+float3(0,1,1)),CloudHash(cell+float3(1,1,1)),f.x),f.y),f.z);
}
float CloudDensity(float3 world) {
    float h=(world.y-cloudShape.w)/cloudLayer.x;
    if(h<=0||h>=1)return 0;
    float2 wind=cloudLayer.zw*cloudQuality.x*skyView.w;
    float3 p=float3((world.x-wind.x)*cloudLayer.y,h*2,(world.z-wind.y)*cloudLayer.y);
    float n=.65*CloudNoise(p)+.35*CloudNoise(p*2.03+float3(11,7,19));
    return saturate((n-(1-cloudShape.y))*3)*smoothstep(0,.15,h)*(1-smoothstep(.65,1,h))*cloudShape.z;
}
float4 SkyClouds(float3 ray,float sceneDistance,float2 pixel) {
    if(cloudShape.x<.5||cloudShape.y<=0||cloudShape.z<=0)return 0;
    float3 origin=cameraPositionAndAspect.xyz*skyView.z;origin.y+=skyView.y;
    float lo=0,hi=min(sceneDistance*skyView.z,cloudQuality.y);
    if(abs(ray.y)<1e-5) {
        if(origin.y<=cloudShape.w||origin.y>=cloudShape.w+cloudLayer.x)return 0;
    } else {
        float a=(cloudShape.w-origin.y)/ray.y,b=(cloudShape.w+cloudLayer.x-origin.y)/ray.y;
        lo=max(lo,min(a,b));hi=min(hi,max(a,b));
    }
    if(hi<=lo)return 0;
    uint steps=uint(clamp(skyView.x,16,192));float ds=(hi-lo)/steps;
    float jitter=cloudQuality.w>.5?CloudBlueNoise(pixel):.5;
    float transmittance=1;float3 source=0;
    float phase=Phase(dot(ray,sunDirectionIntensity.xyz),.4);
    for(uint i=0;i<steps;++i) {
        float3 world=origin+ray*(lo+(float(i)+jitter)*ds);
        float density=CloudDensity(world);
        if(density<=0)continue;
        float sunT=0;
        if(sunDirectionIntensity.y>0) {
            sunT=1;
            if(cloudQuality.z>.5) {
                float lightEnd=(cloudShape.w+cloudLayer.x-world.y)/sunDirectionIntensity.y;
                float lightStep=lightEnd/4,tau=0;
                for(uint l=0;l<4;++l)tau+=CloudDensity(world+sunDirectionIntensity.xyz*((float(l)+.5)*lightStep))*lightStep;
                sunT=exp(-tau);
            }
        }
        float stepT=exp(-density*ds);
        float3 sunlight=lerp(float3(1,.4,.15),float3(1,.98,.94),saturate(sunDirectionIntensity.y*4));
        // Broad white direct illumination keeps sunlit cloud bodies bright from
        // every viewing angle. The phase term adds a softer forward-scattering
        // accent; self-shadow transmittance still darkens occluded cloud layers.
        float direct=sunDirectionIntensity.y>0?sunDirectionIntensity.w*sunT:0;
        float3 illumination=float3(.42,.46,.52)+sunlight*direct*(.38+phase*1.4);
        source+=transmittance*(1-stepT)*illumination;
        transmittance*=stepT;
        if(transmittance<.005)break;
    }
    float opacity=1-transmittance;
    return float4(SkyDisplay(source/max(opacity,1e-6))*opacity,opacity);
}
#include "neural_sky.slang"
float4 SkyLayer(float3 ray,float sceneDistance,bool background,float2 pixel) {
    if(skyAir.x<.5)return 0;
    float4 clouds=SkyClouds(ray,background?cloudQuality.y/skyView.z:sceneDistance,pixel);
    if(background) {
        float3 sky=neuralSkyParameters.x>.5 && ray.y>=0 && sunDirectionIntensity.y>=0
            ? SkyDisplay(NeuralSkyRadiance(ray,sunDirectionIntensity.xyz,neuralSkyParameters.y)*sunDirectionIntensity.w)
            : SkyAtmosphere(ray);
        return float4(clouds.rgb+(1-clouds.a)*sky,1);
    }
    return clouds;
}
