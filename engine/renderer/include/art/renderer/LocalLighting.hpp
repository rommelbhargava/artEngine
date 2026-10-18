#pragma once
#include <art/core/Result.hpp>
#include <array>
#include <algorithm>
#include <cmath>
#include <span>
#include <vector>
namespace art::renderer {
enum class LocalLightType { Point, Spot, Rectangle };
struct LocalLight {
    LocalLightType type=LocalLightType::Point;
    std::array<float,3> position{},color{1,1,1},direction{0,-1,0};
    // Point/spot intensity is radiant intensity. Rectangle intensity is radiance.
    // Source positions/ranges use world units.
    float intensity=1,range=10,inner_angle=0.35f,outer_angle=0.6f,min_distance=0.05f;
    // Rectangle half-axes must be nonzero and perpendicular. cross(U,V) is the
    // emitting normal. intensity is linear radiance, not point radiant intensity.
    std::array<float,3> half_u{.5f,0,0},half_v{0,-.5f,0};
};
struct PackedLocalLight {std::array<float,16> values{};};
static_assert(sizeof(PackedLocalLight)==64);
inline float LocalDistanceAttenuation(float distanceSquared,float range,float minDistanceSquared) {
    const float ratio=distanceSquared/(range*range);
    const float window=std::max(0.f,1.f-ratio*ratio);
    return window*window/std::max(distanceSquared,minDistanceSquared);
}
inline float LocalSpotAttenuation(float cosine,float innerCosine,float outerCosine) {
    const float t=std::clamp((cosine-outerCosine)/(innerCosine-outerCosine),0.f,1.f);
    return t*t*(3-2*t);
}
// Maps source world coordinates to renderer coordinates: (p-origin)*unitsPerWorld.
// Point/spot intensity scales by unitsPerWorld^2, preserving inverse-square illumination.
// Rectangle half-axes scale with coordinates; radiance remains unchanged.
inline Result<std::vector<PackedLocalLight>> PackLocalLights(std::span<const LocalLight> lights,
    std::array<float,3> origin={},float unitsPerWorld=1) {
    auto invalid=[] {return Result<std::vector<PackedLocalLight>>::Failure(Error{ErrorCode::InvalidArgument,"Invalid local light or normalization"});};
    if(lights.size()>64||!std::isfinite(unitsPerWorld)||unitsPerWorld<=0)return invalid();
    for(float v:origin)if(!std::isfinite(v))return invalid();
    std::vector<PackedLocalLight> packed;packed.reserve(lights.size());
    for(const auto& light:lights) {
        if(light.type!=LocalLightType::Point&&light.type!=LocalLightType::Spot&&light.type!=LocalLightType::Rectangle)return invalid();
        if(!std::isfinite(light.intensity)||light.intensity<0||!std::isfinite(light.range)||light.range<=0||
           !std::isfinite(light.min_distance)||light.min_distance<=0)return invalid();
        float lengthSquared=0;
        for(unsigned d=0;d<3;++d) {
            if(!std::isfinite(light.position[d])||!std::isfinite(light.color[d])||light.color[d]<0||!std::isfinite(light.direction[d]))return invalid();
            lengthSquared+=light.direction[d]*light.direction[d];
        }
        const bool spot=light.type==LocalLightType::Spot;
        if(spot&&(!std::isfinite(lengthSquared)||lengthSquared<1e-12f||!std::isfinite(light.inner_angle)||
            !std::isfinite(light.outer_angle)||light.inner_angle<0||light.inner_angle>=light.outer_angle||light.outer_angle>=1.5707963f))return invalid();
        if(light.type==LocalLightType::Rectangle) {
            PackedLocalLight p;float u2=0,v2=0,uv=0;
            for(unsigned d=0;d<3;++d){if(!std::isfinite(light.half_u[d])||!std::isfinite(light.half_v[d]))return invalid();
                u2+=light.half_u[d]*light.half_u[d];v2+=light.half_v[d]*light.half_v[d];uv+=light.half_u[d]*light.half_v[d];
                p.values[d]=(light.position[d]-origin[d])*unitsPerWorld;p.values[4+d]=light.color[d];
                p.values[8+d]=light.half_u[d]*unitsPerWorld;p.values[12+d]=light.half_v[d]*unitsPerWorld;}
            if(u2<1e-12f||v2<1e-12f||!std::isfinite(u2+v2)||std::abs(uv)>1e-4f*(std::sqrt(u2)*std::sqrt(v2)))return invalid();
            p.values[3]=(light.range+std::sqrt(u2+v2))*unitsPerWorld;p.values[7]=light.intensity;p.values[15]=2;
            for(float v:p.values)if(!std::isfinite(v))return invalid();
            const float scaledU2=u2*unitsPerWorld*unitsPerWorld,scaledV2=v2*unitsPerWorld*unitsPerWorld;
            if(p.values[3]*p.values[3]<=0||!std::isfinite(p.values[3]*p.values[3])||scaledU2<=0||scaledV2<=0||
               p.values[3]<=std::sqrt(scaledU2+scaledV2))return invalid();
            packed.push_back(p);continue;
        }
        PackedLocalLight p;
        for(unsigned d=0;d<3;++d) {
            p.values[d]=(light.position[d]-origin[d])*unitsPerWorld;
            p.values[4+d]=light.color[d];
            p.values[8+d]=spot?light.direction[d]/std::sqrt(lengthSquared):0;
        }
        p.values[3]=light.range*unitsPerWorld;
        p.values[7]=light.intensity*unitsPerWorld*unitsPerWorld;
        p.values[11]=spot?std::cos(light.outer_angle):0;
        p.values[12]=spot?std::cos(light.inner_angle):1;
        p.values[13]=spot?1.f:0.f;
        p.values[14]=light.min_distance*unitsPerWorld*light.min_distance*unitsPerWorld;
        for(float v:p.values)if(!std::isfinite(v))return invalid();
        if(p.values[3]<=0||p.values[3]*p.values[3]<=0||p.values[14]<=0||!std::isfinite(p.values[3]*p.values[3])||
           (spot&&p.values[12]<=p.values[11]))return invalid();
        packed.push_back(p);
    }
    return Result<std::vector<PackedLocalLight>>::Success(std::move(packed));
}
}
