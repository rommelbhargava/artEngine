#pragma once
#include <algorithm>
#include <array>
#include <cmath>
namespace art::qhwi_adapter {
struct FogBox {
    std::array<float,3> position{},size{.01f,.01f,.01f},color{.65f,.75f,.85f};
    float density=150.f;
    bool enabled=true;
};
struct FogControls {
    static constexpr unsigned capacity=3;
    std::array<FogBox,capacity> boxes{};
    unsigned count=0,selected=0;
    bool enabled=true,show_bounds=true,add_requested=false,place_requested=false;
    float placement_distance=.01f;
    int steps=64;
    float ambient=.08f,sun_gain=2.f,anisotropy=.3f;
    bool sun_shadows=true;
    float shadow_softness=4.f; // atlas texels or RT volume filter strength; 0 uses hard shadows
    int debug_view=0; // composite, scattering only, transmittance
};
// Unit-length world ray; clamp the segment to visible opaque depth.
inline std::array<float,2> FogRayInterval(const FogBox& box,
    std::array<float,3> origin,std::array<float,3> direction,float distance) {
    float lo=0,hi=std::max(0.f,distance);
    if(!box.enabled||box.density<=0)return {};
    for(unsigned axis=0;axis<3;++axis) {
        const float half=std::max(box.size[axis],0.f)*.5f;
        if(half==0)return {};
        const float relative=origin[axis]-box.position[axis];
        if(std::abs(direction[axis])<1e-8f) {if(std::abs(relative)>half)return {};}
        else {
            const float a=(-half-relative)/direction[axis],b=(half-relative)/direction[axis];
            lo=std::max(lo,std::min(a,b));hi=std::min(hi,std::max(a,b));
        }
    }
    return hi>lo?std::array<float,2>{lo,hi}:std::array<float,2>{};
}
}
