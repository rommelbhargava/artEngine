#pragma once
#include <array>
#include <algorithm>
#include <cmath>
#include "FogVolumes.hpp"
#include "SkyControls.hpp"
#include "RayTracingControls.hpp"
#include "TreeWindControls.hpp"
namespace art::qhwi_adapter {
enum class AmbientOcclusionRequest : unsigned char { Off, Ssao, Gtao };
inline const char* AmbientOcclusionName(AmbientOcclusionRequest value) {
    switch(value) {
    case AmbientOcclusionRequest::Ssao: return "SSAO";
    case AmbientOcclusionRequest::Gtao: return "GTAO";
    default: return "Off";
    }
}
struct LightingControls {
    FogControls fog;
    SkyControls sky;
    RayTracingControls ray;
    TreeWindControls wind;
    bool shadows=true,local_points=true,local_spots=true,clustered=false;
    bool cluster_available=false;
    bool ibl=false,cascades=false,shadow_cache=true,caster_culling=true,cascade_debug=false;
    float shadow_distance=1.5f,split_lambda=.8f,cascade_blend=.1f;
    std::size_t shadow_casters=0,shadow_batches=0;
    bool shadow_cache_hit=false;
    float environment_rotation=0,environment_exposure=0;
    std::size_t local_count=0;
    bool local_areas=true;
    std::size_t area_count=0;
    float local_gain=1;
    float azimuth=35, elevation=55, intensity=3, ambient=0.08f, bias=0.001f;
    bool sun_animation=false;
    float sun_day_seconds=120, sun_phase=0;
    // Shared AO output is neutral white when Off or when depth is unavailable.
    AmbientOcclusionRequest ambient_occlusion=AmbientOcclusionRequest::Off;
    bool sampled_depth_available=false;
    float ao_radius=.03f,ao_strength=1.f,ao_bias=.0002f;
    bool ao_debug=false;
};
using LightVector=std::array<float,3>;
inline float LightDot(LightVector a,LightVector b) {return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];}
inline LightVector LightNormalize(LightVector a) {
    const float length=std::sqrt(LightDot(a,a));
    if(length<1e-8f)return {0,1,0};
    for(auto& value:a)value/=length;
    return a;
}
inline LightVector LightCross(LightVector a,LightVector b) {
    return {a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]};
}
// Five float4 vectors appended after the camera constants: orthographic rows,
// world-space direction/intensity, then shadow-enable/bias/ambient/map texel size.
inline std::array<float,20> BuildDirectionalConstants(LightVector minimum,LightVector maximum,const LightingControls& control) {
    const float az=control.azimuth*0.01745329252f,el=control.elevation*0.01745329252f;
    const LightVector sun{std::cos(el)*std::sin(az),std::sin(el),std::cos(el)*std::cos(az)};
    const LightVector forward{-sun[0],-sun[1],-sun[2]};
    const auto right=LightNormalize(LightCross(forward,std::abs(forward[1])>0.99f ? LightVector{0,0,1}:LightVector{0,1,0}));
    const auto up=LightCross(right,forward);
    std::array<LightVector,3> axes{right,up,forward};
    std::array<float,20> result{};
    for(unsigned axis=0;axis<3;++axis) {
        float lo=1e30f,hi=-1e30f;
        for(unsigned corner=0;corner<8;++corner) {
            LightVector p{};
            for(unsigned d=0;d<3;++d)p[d]=(corner&(1<<d))?maximum[d]:minimum[d];
            const float v=LightDot(p,axes[axis]);lo=std::min(lo,v);hi=std::max(hi,v);
        }
        const float padding=std::max(0.002f,(hi-lo)*0.03f);
        lo-=padding;hi+=padding;
        const float scale=(axis==2?1.f:2.f)/(hi-lo);
        for(unsigned d=0;d<3;++d)result[axis*4+d]=axes[axis][d]*scale;
        result[axis*4+3]=axis==2?-lo*scale:-(hi+lo)/(hi-lo);
    }
    for(unsigned d=0;d<3;++d)result[12+d]=sun[d];
    result[15]=control.intensity;
    result[16]=control.shadows?1.f:0.f;result[17]=control.bias;result[18]=control.ambient;result[19]=1.f/2048;
    return result;
}
}
