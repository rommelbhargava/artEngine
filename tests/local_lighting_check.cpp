#include <art/renderer/LocalLighting.hpp>
#include <iostream>
#include <limits>
#include <cstdlib>
using namespace art::renderer;
int main() {
    int n=0;auto check=[&](bool ok){++n;if(!ok){std::cerr<<"Failed check "<<n<<"\n";std::exit(1);}};
    LocalLight point;point.range=100000;point.intensity=4;
    const auto a=LocalDistanceAttenuation(1,point.range,.01f),b=LocalDistanceAttenuation(4,point.range,.01f);
    check(std::abs(a/b-4)<1e-5f);
    check(LocalDistanceAttenuation(100,10,.01f)==0);
    check(LocalDistanceAttenuation(121,10,.01f)==0);
    check(std::isfinite(LocalDistanceAttenuation(0,10,.01f)));
    check(LocalSpotAttenuation(.9f,.9f,.7f)==1);
    check(LocalSpotAttenuation(.7f,.9f,.7f)==0);
    check(std::abs(LocalSpotAttenuation(.8f,.9f,.7f)-.5f)<1e-5f);
    LocalLight spot;spot.type=LocalLightType::Spot;spot.direction={0,-2,0};
    const std::array lights{point,spot};
    auto normal=PackLocalLights(lights),scaled=PackLocalLights(lights,{2,3,4},.01f);
    check(bool(normal)&&bool(scaled));
    check(normal.Value()[1].values[9]==-1&&normal.Value()[1].values[13]==1);
    const auto& p=normal.Value()[0].values;const auto& q=scaled.Value()[0].values;
    check(std::abs(p[7]*LocalDistanceAttenuation(4,p[3],p[14])-q[7]*LocalDistanceAttenuation(.0004f,q[3],q[14]))<1e-5f);
    check(std::abs(q[0]+.02f)<1e-6f&&std::abs(q[1]+.03f)<1e-6f&&std::abs(q[2]+.04f)<1e-6f);
    check(bool(PackLocalLights({})));
    auto reject=[&](LocalLight l){check(!PackLocalLights(std::span(&l,1)));};
    auto invalid=point;invalid.intensity=-1;reject(invalid);
    invalid=point;invalid.range=0;reject(invalid);
    invalid=point;invalid.min_distance=0;reject(invalid);
    invalid=point;invalid.color[0]=-1;reject(invalid);
    invalid=point;invalid.position[1]=std::numeric_limits<float>::infinity();reject(invalid);
    invalid=spot;invalid.direction={};reject(invalid);
    invalid=spot;invalid.inner_angle=invalid.outer_angle;reject(invalid);
    invalid=spot;invalid.outer_angle=2;reject(invalid);
    invalid=spot;invalid.inner_angle=-1;reject(invalid);
    invalid=point;invalid.intensity=std::numeric_limits<float>::quiet_NaN();reject(invalid);
    invalid=point;invalid.range=1e-30f;reject(invalid);
    invalid=point;invalid.type=static_cast<LocalLightType>(99);reject(invalid);
    invalid=spot;invalid.direction[0]=std::numeric_limits<float>::infinity();reject(invalid);
    check(!PackLocalLights(lights,{std::numeric_limits<float>::quiet_NaN(),0,0}));
    check(!PackLocalLights(lights,{},0));
    check(!PackLocalLights(lights,{},std::numeric_limits<float>::max()));
    std::vector<LocalLight> many(65);check(!PackLocalLights(many));
    many.resize(64);check(bool(PackLocalLights(many)));
    std::cout<<n<<" local-light validation, attenuation, cone and normalization checks passed\n";
}
