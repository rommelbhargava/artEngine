#pragma once
namespace art::qhwi_adapter {
struct SkyControls {
    bool enabled=true,clouds=true,cloud_shadows=true;
    bool replace_imported=true;
    float exposure=1,rayleigh=1,mie=1;
    float coverage=.55f,density=3,base_height=2000,thickness=1000;
    float scale=.8f,wind_speed=15,wind_angle=0;
    float observer_height=100,meters_per_unit=1000;
    int steps=64;
    bool cloud_blue_noise=true;
    int model=0; // 0: single scattering, 1: trained MLDSM clear-sky dome
    float turbidity=2;
    float fixed_time=-1;
};
}
