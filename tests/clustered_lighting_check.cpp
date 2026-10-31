#include <art/renderer/ClusteredLighting.hpp>
#include <iostream>
#include <cstdlib>
#include <random>
int main() {
    using namespace art::renderer;
    unsigned checks=0;
    auto check=[&](bool value) {++checks;if(!value){std::cerr<<"Cluster check failed: "<<checks<<"\n";std::exit(1);}};
    ClusterGrid grid;
    check(ClusterListBytes(grid).Value()==16*9*24*17*4);
    for(const ClusterGrid bad: {ClusterGrid{0,9,24,16},ClusterGrid{129,9,24,16},ClusterGrid{16,0,24,16},
         ClusterGrid{16,129,24,16},ClusterGrid{16,9,0,16},ClusterGrid{16,9,65,16},
         ClusterGrid{16,9,24,0},ClusterGrid{16,9,24,65},ClusterGrid{128,128,64,64}})check(!ClusterListBytes(bad));
    for(bool shadows:{false,true}) {
        auto plan=BuildClusteredLightingPlan(shadows);check(bool(plan));
        check(plan.Value().passes.size()==(shadows?3:2));
        const auto& first=plan.Value().passes.front();const auto& last=plan.Value().passes.back();
        check(first.name=="Cluster assignment"&&last.name=="PBR scene");
        check(std::find(last.dependencies.begin(),last.dependencies.end(),first.id)!=last.dependencies.end());
        auto resource=std::find_if(plan.Value().resources.begin(),plan.Value().resources.end(),[](const auto& r){return r.name=="cluster-light-lists";});
        check(resource!=plan.Value().resources.end());
        check(!resource->imported&&resource->buffer&&resource->buffer->size_bytes==ClusterListBytes(grid).Value());
        check(resource->first_pass==0&&resource->last_pass==plan.Value().passes.size()-1);
        check(first.uses.back().state==art::rhi::ResourceState::ShaderWrite);
        check(std::any_of(last.uses.begin(),last.uses.end(),[&](const auto& use){return use.resource==resource->id&&use.state==art::rhi::ResourceState::ShaderRead;}));
    }
    check(!BuildClusteredLightingPlan(true,{0,1,1,1}));
    // The scene loads the hardware depth produced by the prepass.
    const auto depthPlan=BuildClusteredLightingPlan(true,{},true,true);check(bool(depthPlan));
    check(depthPlan.Value().passes.size()==5);
    const auto& aoPass=depthPlan.Value().passes[3];check(aoPass.name=="Ambient occlusion");
    const auto& prepass=depthPlan.Value().passes[2];const auto& colorPass=depthPlan.Value().passes.back();
    check(prepass.name=="Depth prepass");
    check(std::find(colorPass.dependencies.begin(),colorPass.dependencies.end(),prepass.id)!=colorPass.dependencies.end());
    const auto depth=std::find_if(depthPlan.Value().resources.begin(),depthPlan.Value().resources.end(),[](const auto& r){return r.name=="viewer-depth";});
    check(depth!=depthPlan.Value().resources.end());
    const auto linear=std::find_if(depthPlan.Value().resources.begin(),depthPlan.Value().resources.end(),[](const auto& r){return r.name=="scene-linear-depth";});
    check(linear!=depthPlan.Value().resources.end());
    check(std::find(aoPass.dependencies.begin(),aoPass.dependencies.end(),prepass.id)!=aoPass.dependencies.end());
    const auto ao=std::find_if(depthPlan.Value().resources.begin(),depthPlan.Value().resources.end(),[](const auto& r){return r.name=="ambient-occlusion";});
    check(ao!=depthPlan.Value().resources.end());
    check(std::any_of(aoPass.uses.begin(),aoPass.uses.end(),[&](const auto& u){return u.resource==ao->id&&u.access==art::render_graph::Access::Write&&u.state==art::rhi::ResourceState::ShaderWrite;}));
    check(std::any_of(colorPass.uses.begin(),colorPass.uses.end(),[&](const auto& u){return u.resource==ao->id&&u.access==art::render_graph::Access::Read&&u.state==art::rhi::ResourceState::ShaderRead;}));
    check(std::any_of(prepass.uses.begin(),prepass.uses.end(),[&](const auto& u){return u.resource==linear->id&&u.state==art::rhi::ResourceState::ColorAttachment&&u.access==art::render_graph::Access::Write;}));
    check(std::any_of(colorPass.uses.begin(),colorPass.uses.end(),[&](const auto& u){return u.resource==linear->id&&u.state==art::rhi::ResourceState::ShaderRead&&u.access==art::render_graph::Access::Read;}));
    check(std::any_of(colorPass.uses.begin(),colorPass.uses.end(),[&](const auto& u){return u.resource==depth->id&&u.access==art::render_graph::Access::Read;}));
    std::mt19937 random(7102);std::uniform_real_distribution<float> unit(0,1);
    // Points sampled inside the actual perspective cell must never lose a sphere
    // containing that point, including wide/tall aspects and near-plane depths.
    for(float aspect:{.5f,1.f,16.f/9,3.f})for(float nearPlane:{.0001f,.005f})for(unsigned trial=0;trial<5000;++trial) {
        const unsigned x=random()%grid.columns,y=random()%grid.rows,z=random()%grid.slices;
        auto box=ClusterCellBounds(grid,x,y,z,aspect,nearPlane,20);
        const float depth=nearPlane*std::pow(20/nearPlane,(z+unit(random))/grid.slices);
        const std::array<float,3> point{(2*(x+unit(random))/grid.columns-1)*.75f*aspect*depth,
            (1-2*(y+unit(random))/grid.rows)*.75f*depth,depth};
        std::array<float,3> direction{unit(random)-.5f,unit(random)-.5f,unit(random)-.5f};
        const float length=std::sqrt(direction[0]*direction[0]+direction[1]*direction[1]+direction[2]*direction[2]);
        const float radius=std::max(1e-6f,depth*.1f*unit(random));
        auto center=point;for(unsigned d=0;d<3;++d)center[d]+=direction[d]/length*radius*.999f;
        check(ClusterSphereIntersects(box,center,radius));
    }
    const auto box=ClusterCellBounds(grid,8,4,0,16.f/9,.0001f,20);
    check(ClusterSphereIntersects(box,{0,0,0},.001f)); // straddles camera/near plane
    check(!ClusterSphereIntersects(box,{10,10,10},.1f));
    std::cout<<checks<<" clustered lighting checks passed\n";
}
