#include <art/qhwi-adapter/QhwiAdapter.hpp>
#include <array>
#include <cstdlib>
#include <iostream>
#include <vector>

// Explicit real-device regression: depth readback and four AO modes in one run.
// No external scene assets are required; the fixture is three intersecting walls.
int main() {
    using namespace art::qhwi_adapter;
    _putenv_s("ART_AO_SELF_TEST","1");
    _putenv_s("ART_AO_REQUIRE_OCCLUSION","1");
    _putenv_s("ART_VIEWER_DURATION_MS","10000");
    _putenv_s("ART_VIEWER_WIDTH","640");_putenv_s("ART_VIEWER_HEIGHT","480");
    _putenv_s("ART_VIEWER_LOCK_VIEWPORT","1");_putenv_s("ART_VIEWER_LOCK_CAMERA","1");
    _putenv_s("ART_VIEWER_CAMERA","0,0,2,0,0");
    _putenv_s("ART_AO_RADIUS","0.2");_putenv_s("ART_VIEWER_HIDE_UI","1");
    _putenv_s("ART_AO_DEBUG","ao");
    std::vector<float> vertices;std::vector<std::uint32_t> indices;
    auto quad=[&](std::array<float,3> a,std::array<float,3> u,std::array<float,3> v) {
        const auto first=static_cast<std::uint32_t>(vertices.size()/12);
        for(unsigned corner=0;corner<4;++corner) {
            const float x=corner==1||corner==2?1.f:0.f,y=corner>=2?1.f:0.f;
            vertices.insert(vertices.end(),{a[0]+u[0]*x+v[0]*y,a[1]+u[1]*x+v[1]*y,a[2]+u[2]*x+v[2]*y,
                0,0,1,1,1,1,1,x,y});
        }
        for(unsigned i:{0u,1u,2u,0u,2u,3u})indices.push_back(first+i);
    };
    quad({-.8f,-.6f,-.4f},{1.6f,0,0},{0,1.2f,0});
    quad({-.8f,-.6f,.7f},{1.6f,0,0},{0,0,-1.1f});
    quad({-.8f,-.6f,-.4f},{0,0,1.1f},{0,1.2f,0});
    PbrDraw draw;draw.index_count=static_cast<std::uint32_t>(indices.size());draw.double_sided=true;
    const std::array draws{draw};const std::array instances{PbrInstance{}};
    const std::array passes{PbrFramePass::DirectionalShadow,PbrFramePass::DepthPrepass,PbrFramePass::AmbientOcclusion,PbrFramePass::Scene};
    std::cout<<std::unitbuf;
    return RunInstancedPbrGeometry(vertices,indices,draws,instances,passes)?0:1;
}
