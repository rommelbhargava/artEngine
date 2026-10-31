#pragma once
#include <string>
namespace art::qhwi_adapter {
struct RayTracingControls {
    bool shadows=false,reflections=false,volume_shadows=false;
    bool available=false,ready=false;
    int reflection_samples=2,volume_stride=2;
    float distance=2,bias=.00001f,reflection_gain=1;
    float lighting_ms=0;
    std::string status="Not initialized";
};
}
