#pragma once
#include <art/qhwi-adapter/QhwiAdapter.hpp>
#include <qhwi/qhwi.h>
#include "TreeWindControls.hpp"
#include <bit>
#include <algorithm>
#include <vector>
#include <cmath>
#include <fstream>
#include <map>
#include <cstring>
namespace art::qhwi_adapter {
class TreeWind {
    struct RestVertex {std::array<float,4> position,normal;std::array<unsigned,4> address;};
    qre::RefCountPtr<qhwi::Buffer> rest_,vertices_;
    qre::RefCountPtr<qhwi::DescriptorSetLayout> bindings_;
    qre::RefCountPtr<qhwi::DescriptorSet> set_;
    qre::RefCountPtr<qhwi::PipelineLayout> layout_;
    qre::RefCountPtr<qhwi::ComputePipeline> pipeline_;
    unsigned count_=0,stride_=0;
    std::array<float,4> previous_{};bool recorded_=false;
public:
    unsigned Count()const{return count_;}
    bool Initialize(qhwi::Device* device,qhwi::CommandQueue* queue,qhwi::Buffer* output,
        std::span<const float> vertices,unsigned stride,std::span<const unsigned> indices,std::span<const PbrDraw> draws) {
        std::map<unsigned,std::array<float,2>> selected;
        for(const auto& draw:draws)if(draw.wind_root_height[1]>0)
            for(std::size_t i=draw.first_index;i<std::size_t(draw.first_index)+draw.index_count;++i) {
                auto [it,added]=selected.emplace(indices[i],draw.wind_root_height);
                if(!added&&it->second!=draw.wind_root_height)return false;
            }
        if(selected.empty())return true;
        std::vector<RestVertex> data;data.reserve(selected.size());
        for(const auto& [vertex,root]:selected) {
            if(std::size_t(vertex)*stride+6>vertices.size())return false;
            const auto* v=vertices.data()+std::size_t(vertex)*stride;
            // Root/height-derived phase is shared by all primitives of a tree.
            float phase=std::fmod(std::abs(root[0]*13.37f+root[1]*7.13f),6.2831853f);
            data.push_back({{v[0],v[1],v[2],root[0]},{v[3],v[4],v[5],root[1]},
                {vertex,std::bit_cast<unsigned>(phase),0,0}});
        }
        count_=unsigned(data.size());stride_=stride;vertices_=output;
        rest_=device->createBuffer(qhwi::BufferDesc().setName("tree_wind_rest")
            .setSize(data.size()*sizeof(RestVertex)).setUsage(qhwi::BufferUsage_StructuredBuffer).setAutomaticBarriers(true));
        bindings_=device->createDescriptorSetLayout(qhwi::DescriptorSetLayoutDesc()
            .addStructuredBuffer(0,qhwi::ShaderStage_Compute).addStorageBuffer(0,qhwi::ShaderStage_Compute));
        if(!rest_||!bindings_)return false;
        layout_=device->createPipelineLayout(qhwi::PipelineLayoutDesc().addDescriptorSetLayout(bindings_.Get())
            .addPushConstantRange({.shaderRegister=0,.shaderStages=qhwi::ShaderStage_Compute,.size=32}));
        std::ifstream input(std::string(ART_QHWI_SHADER_DIR)+"/tree_wind.dxil",std::ios::binary|std::ios::ate);
        if(!input)return false;std::vector<char> bytes(std::size_t(input.tellg()));input.seekg(0);input.read(bytes.data(),bytes.size());
        auto shader=device->createShader(qhwi::ShaderDesc().setShaderType(qhwi::ShaderType::eCompute).setEntryPointName("computeMain"),bytes.data(),bytes.size());
        if(!layout_||!shader)return false;
        pipeline_=device->createComputePipeline(qhwi::ComputePipelineDesc().setName("tree_wind").setLayout(layout_.Get()).setComputeShader(shader.Get()));
        set_=device->createDescriptorSet(qhwi::DescriptorSetDesc(bindings_.Get()).addStructuredBuffer(0,rest_.Get(),sizeof(RestVertex)).addStorageBuffer(0,output,4));
        if(!pipeline_||!set_)return false;
        auto commands=device->createCommandList(queue,{.name="tree_wind_upload",.supportsAutomaticBarriers=true});
        if(!commands)return false;
        commands->begin();commands->beginTransferPass();commands->updateBuffer(rest_.Get(),0,data.data(),data.size()*sizeof(RestVertex));
        commands->endTransferPass();commands->end();qhwi::CommandList* lists[]{commands.Get()};queue->executeCommandLists(1,lists);queue->waitForIdle();return true;
    }
    bool Record(qhwi::CommandList* commands,const TreeWindControls& control,float time) {
        if(!count_)return false;
        const float angle=control.direction*.01745329252f;
        std::array<float,4> motion{time,control.enabled?std::clamp(control.strength,0.f,.08f):0.f,std::cos(angle),std::sin(angle)};
        if(motion[1]==0)motion[0]=0;
        if(recorded_&&motion==previous_)return false;
        const unsigned groups=(count_+63)/64,x=std::min(groups,1024u),y=(groups+x-1)/x;
        struct Constants {std::array<float,4> motion;std::array<unsigned,4> layout;} data{motion,{count_,stride_,x*64,0}};
        commands->setState(rest_.Get(),qhwi::BufferState_ComputeShader_StorageRead);
        commands->setState(vertices_.Get(),qhwi::BufferState_ComputeShader_StorageWrite);
        commands->beginComputePass();commands->bindComputePipeline(pipeline_.Get());commands->bindComputeDescriptorSet(set_.Get());
        commands->pushComputeConstants(layout_.Get(),&data);commands->dispatch(x,y,1,64,1,1);commands->endComputePass();
        commands->addGlobalBarrier({.srcStages=qhwi::PipelineStage_AllCommands,.srcAccess=qhwi::AccessMode_MemoryReadWrite,
            .dstStages=qhwi::PipelineStage_AllCommands,.dstAccess=qhwi::AccessMode_MemoryReadWrite});
        previous_=motion;recorded_=true;return true;
    }
};
}
