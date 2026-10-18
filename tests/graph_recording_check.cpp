#include <art/render-graph/GraphExecutor.hpp>
#include <array>
#include <cstdlib>
#include <iostream>
#include <string>
using namespace art;
using namespace art::render_graph;
using rhi::ResourceState;
class Commands:public rhi::ICommandList {
public:
    rhi::CommandState state=rhi::CommandState::Recording;
    bool fail=false;
    unsigned lifecycle=0;
    std::vector<std::string> events;
    std::vector<rhi::BufferBarrier> buffers;
    std::vector<rhi::TextureBarrier> textures;
    rhi::QueueHandle Queue()const noexcept override{return {1,0,1};}
    rhi::CommandState State()const noexcept override{return state;}
    Result<void> Begin()override{++lifecycle;return Result<void>::Success();}
    Result<void> End()override{++lifecycle;return Result<void>::Success();}
    Result<void> Reset()override{++lifecycle;return Result<void>::Success();}
    Result<void> Barrier(const rhi::BufferBarrier& b)override {
        buffers.push_back(b);events.push_back("buffer");return Outcome();
    }
    Result<void> Barrier(const rhi::TextureBarrier& b)override {
        textures.push_back(b);events.push_back("texture");return Outcome();
    }
    Result<void> CopyBuffer(const rhi::BufferCopy&)override{return Outcome();}
    Result<void> Outcome(){return fail?Result<void>::Failure(Error{ErrorCode::DeviceLost,"test failure"}):Result<void>::Success();}
};
int main() {
    unsigned checks=0;
    auto check=[&](bool success){++checks;if(!success){std::cerr<<"Graph recording check failed: "<<checks<<"\n";std::exit(1);}};
    RenderGraph graph;
    auto cells=graph.CreateTransientBuffer("cells",{32,rhi::BufferUsage::Storage});
    auto shadow=graph.Import("shadow"),color=graph.Import("color");
    (void)graph.AddPass("assign",{{cells,Access::Write,ResourceState::ShaderWrite}});
    (void)graph.AddPass("shadow",{{shadow,Access::Write,ResourceState::DepthAttachment}});
    (void)graph.AddPass("scene",{{cells,Access::Read,ResourceState::ShaderRead},{shadow,Access::Read,ResourceState::ShaderRead},{color,Access::Write,ResourceState::ColorAttachment}});
    auto result=graph.Compile();check(bool(result));const auto plan=result.Value();
    const rhi::BufferHandle buffer{1,0,1};const rhi::TextureHandle depth{2,0,1},target{2,1,1};
    const std::array buffers{BufferBinding{cells,buffer,ResourceState::ShaderRead}};
    const std::array textures{TextureBinding{shadow,depth},TextureBinding{color,target}};
    GraphExecutor executor;
    Commands commands;
    check(bool(executor.Record(plan,commands,buffers,textures,[&](const auto& p,auto& c){
        check(&c==&commands);commands.events.push_back(p.name);return Result<void>::Success();})));
    check(commands.events==std::vector<std::string>{"buffer","assign","texture","shadow","buffer","texture","texture","scene"});
    check(commands.buffers.size()==2&&commands.textures.size()==3);
    check(commands.buffers[0].before==ResourceState::ShaderRead&&commands.buffers[0].after==ResourceState::ShaderWrite);
    check(commands.buffers[1].before==ResourceState::ShaderWrite&&commands.buffers[1].after==ResourceState::ShaderRead);
    check(commands.textures[1].texture==depth&&commands.textures[1].before==ResourceState::DepthAttachment);
    check(commands.lifecycle==0&&commands.state==rhi::CommandState::Recording);
    auto rejected=[&](const ExecutionPlan& p,std::span<const BufferBinding> bs,std::span<const TextureBinding> ts){
        Commands c;unsigned callbacks=0;
        check(!executor.Record(p,c,bs,ts,[&](const auto&,auto&){++callbacks;return Result<void>::Success();}));
        check(c.events.empty()&&callbacks==0&&c.lifecycle==0);
    };
    rejected(plan,buffers,std::span(textures).first(1)); // Missing late-pass binding: preflight is atomic.
    const std::array duplicate{buffers[0],buffers[0]};rejected(plan,duplicate,textures);
    const std::array invalid{BufferBinding{cells,{}}};rejected(plan,invalid,textures);
    const std::array unknown{BufferBinding{999,buffer}};rejected(plan,unknown,textures);
    const std::array wrongType{TextureBinding{cells,depth},textures[1]};rejected(plan,{},wrongType);
    const std::array wrongInitial{BufferBinding{cells,buffer,ResourceState::Present}};rejected(plan,wrongInitial,textures);
    const std::array overlapping{TextureBinding{shadow,depth},TextureBinding{color,depth}};rejected(plan,buffers,overlapping);
    auto bad=plan;bad.passes.back().id=bad.passes.front().id;rejected(bad,buffers,textures);
    bad=plan;bad.passes.front().dependencies={bad.passes.back().id};rejected(bad,buffers,textures);
    bad=plan;bad.passes.back().uses[0].state=ResourceState::ColorAttachment;rejected(bad,buffers,textures);
    bad=plan;bad.passes.back().uses[1].state=ResourceState::Uniform;rejected(bad,buffers,textures);
    bad=plan;bad.passes.back().uses[0].state=ResourceState(999);rejected(bad,buffers,textures);
    bad=plan;bad.passes.back().uses.push_back(bad.passes.back().uses[0]);rejected(bad,buffers,textures);
    bad=plan;bad.resources.back().id=bad.resources.front().id;rejected(bad,buffers,textures);
    Commands closed;closed.state=rhi::CommandState::Executable;
    check(!executor.Record(plan,closed,buffers,textures));check(closed.events.empty());
    Commands failure;failure.fail=true;unsigned callbacks=0;
    auto failed=executor.Record(plan,failure,buffers,textures,[&](const auto&,auto&){++callbacks;return Result<void>::Success();});
    check(!failed&&failed.GetError().code==ErrorCode::DeviceLost);check(callbacks==0&&failure.events.size()==1);
    check(failed.GetError().context.back().value=="assign");
    Commands callbackFailure;
    auto stopped=executor.Record(plan,callbackFailure,buffers,textures,[&](const auto&,auto&){return Result<void>::Failure(Error{ErrorCode::Cancelled,"pass cancelled"});});
    check(!stopped&&stopped.GetError().code==ErrorCode::Cancelled);check(callbackFailure.events.size()==1&&callbackFailure.lifecycle==0);
    check(stopped.GetError().context.back().value=="assign");
    RenderGraph writes;auto rw=writes.CreateTransientBuffer("rw",{32,rhi::BufferUsage::Storage});
    (void)writes.AddPass("first",{{rw,Access::Write,ResourceState::ShaderWrite}});
    (void)writes.AddPass("second",{{rw,Access::Write,ResourceState::ShaderWrite}});
    (void)writes.AddPass("read",{{rw,Access::Read,ResourceState::ShaderRead}});
    Commands hazard;const std::array rwBinding{BufferBinding{rw,buffer}};
    check(bool(executor.Record(writes.Compile().Value(),hazard,rwBinding)));
    check(hazard.buffers.size()==3&&hazard.buffers[1].before==ResourceState::ShaderWrite&&hazard.buffers[1].after==ResourceState::ShaderWrite);
    RenderGraph aliases;auto a=aliases.CreateTransientBuffer("a",{32,rhi::BufferUsage::Storage});auto b=aliases.CreateTransientBuffer("b",{32,rhi::BufferUsage::Storage});
    (void)aliases.AddPass("a-write",{{a,Access::Write,ResourceState::CopyDestination}});
    const auto aRead=aliases.AddPass("a-read",{{a,Access::Read,ResourceState::Vertex}});
    (void)aliases.AddPass("b-write",{{b,Access::Write,ResourceState::CopyDestination}},{aRead});
    const std::array reuse{BufferBinding{a,buffer},BufferBinding{b,buffer}};
    Commands aliasCommands;check(bool(executor.Record(aliases.Compile().Value(),aliasCommands,reuse)));
    check(aliasCommands.buffers.size()==3&&aliasCommands.buffers[2].before==ResourceState::Vertex);
    // The third binding must be checked against every alias, not only the first.
    auto aliasPlan=aliases.Compile().Value();aliasPlan.resources.push_back({99,"c",false,rhi::BufferDesc{32,rhi::BufferUsage::Storage},2,2});
    const std::array triple{reuse[0],reuse[1],BufferBinding{99,buffer}};
    rejected(aliasPlan,triple,{});
    std::cout<<checks<<" shared graph recording checks passed\n";
}
