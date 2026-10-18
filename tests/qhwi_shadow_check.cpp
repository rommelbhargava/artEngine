#include "DirectionalLighting.hpp"
#include <iostream>
using namespace art::qhwi_adapter;
int main() {
    for(float az:{-180.f,-40.f,0.f,90.f,179.f})for(float el:{5.f,55.f,90.f}) {
        LightingControls controls;controls.azimuth=az;controls.elevation=el;
        for(bool degenerate:{false,true}) {
            LightVector lo{-0.7f,-0.3f,-0.5f},hi{0.8f,0.4f,0.5f};
            if(degenerate)hi=lo;
            const auto rows=BuildDirectionalConstants(lo,hi,controls);
            for(float v:rows)if(!std::isfinite(v))return 1;
            for(unsigned corner=0;corner<8;++corner)for(unsigned axis=0;axis<3;++axis) {
                float v=rows[axis*4+3];
                for(unsigned d=0;d<3;++d)v+=rows[axis*4+d]*((corner&(1<<d))?hi[d]:lo[d]);
                if(v<(axis==2?0.f:-1.f)-1e-5f||v>1.00001f) {std::cerr<<"Bounds clipped\n";return 1;}
            }
            // Moving toward the light must reduce shadow depth, independent of camera.
            float toward=0;
            for(unsigned d=0;d<3;++d)toward+=rows[8+d]*rows[12+d];
            if(toward>=0)return 1;
        }
    }
    LightingControls c;c.shadows=false;c.intensity=7;c.ambient=0.2f;
    const auto rows=BuildDirectionalConstants({-1,-1,-1},{1,1,1},c);
    if(rows[16]!=0||rows[15]!=7||rows[18]!=0.2f)return 1;
    std::cout<<"Directional shadow bounds, degeneracy, depth ordering and controls passed\n";
}
