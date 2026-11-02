#pragma once
#include "FrustumCulling.hpp"
#include <qhwi/qhwi.h>
#include <cstring>
#include <iostream>
namespace art::qhwi_adapter {
// Current-frame prepass occlusion. Resources are double buffered behind viewer fences.
class GpuVisibility {
    qre::RefCountPtr<qhwi::Device> device_;
    qre::RefCountPtr<qhwi::Texture> tiles_;
    qre::RefCountPtr<qhwi::DescriptorSetLayout> tileBindings_,cullBindings_;
    qre::RefCountPtr<qhwi::PipelineLayout> tileLayout_,cullLayout_;
    qre::RefCountPtr<qhwi::ComputePipeline> tilePipeline_,cullPipeline_;
    qre::RefCountPtr<qhwi::DescriptorSet> tileSet_;
    std::array<qre::RefCountPtr<qhwi::DescriptorSet>,2> cullSets_;
    std::array<qre::RefCountPtr<qhwi::Buffer>,2> bounds_,draws_,arguments_,readbacks_;
    std::array<qre::RefCountPtr<qhwi::TimerQuery>,2> queries_;
    std::array<bool,2> submitted_{};
    std::array<std::uint64_t,2> candidates_{};
    std::uint64_t totalCandidates_=0,totalKept_=0,samples_=0;
    double milliseconds_=0;
    float lastMilliseconds_=0;
    std::array<std::uint64_t,2> revisions_{};
    unsigned count_=0,width_=0,height_=0;
public:
    float LastMilliseconds()const{return lastMilliseconds_;}
    void Report()const {std::cout<<"GPU occlusion: samples="<<samples_<<", kept="<<totalKept_<<"/"<<totalCandidates_
        <<", average="<<(samples_?milliseconds_/double(samples_):0)<<"ms\n";}
    template<class Reader> bool Initialize(qhwi::Device* device,unsigned count,unsigned instances,Reader read) {
        device_=device;count_=count;
        tileBindings_=device->createDescriptorSetLayout(qhwi::DescriptorSetLayoutDesc().addTexture(0,qhwi::ShaderStage_Compute).addStorageImage(0,qhwi::ShaderStage_Compute));
        cullBindings_=device->createDescriptorSetLayout(qhwi::DescriptorSetLayoutDesc().addTexture(0,qhwi::ShaderStage_Compute)
            .addStructuredBuffer(1,qhwi::ShaderStage_Compute).addStructuredBuffer(2,qhwi::ShaderStage_Compute)
            .addRWStructuredBuffer(0,qhwi::ShaderStage_Compute).addRWStructuredBuffer(1,qhwi::ShaderStage_Compute));
        if(!tileBindings_||!cullBindings_)return false;
        tileLayout_=device->createPipelineLayout(qhwi::PipelineLayoutDesc().addDescriptorSetLayout(tileBindings_.Get())
            .addPushConstantRange({.shaderRegister=0,.shaderStages=qhwi::ShaderStage_Compute,.size=16}));
        cullLayout_=device->createPipelineLayout(qhwi::PipelineLayoutDesc().addDescriptorSetLayout(cullBindings_.Get())
            .addPushConstantRange({.shaderRegister=0,.shaderStages=qhwi::ShaderStage_Compute,.size=64})
            .addPushConstantRange({.shaderRegister=1,.shaderStages=qhwi::ShaderStage_Compute,.size=16}));
        if(!tileLayout_||!cullLayout_)return false;
        auto make=[&](const char* name,qhwi::PipelineLayout* layout){auto bytes=read(name);
            if(bytes.empty())return qre::RefCountPtr<qhwi::ComputePipeline>{};
            auto shader=device->createShader(qhwi::ShaderDesc().setShaderType(qhwi::ShaderType::eCompute).setEntryPointName("computeMain"),bytes.data(),bytes.size());
            return device->createComputePipeline(qhwi::ComputePipelineDesc().setLayout(layout).setComputeShader(shader.Get()));};
        tilePipeline_=make("visibility_tiles.dxil",tileLayout_.Get());cullPipeline_=make("visibility_cull.dxil",cullLayout_.Get());
        for(unsigned s=0;s<2;++s){
            bounds_[s]=device->createBuffer(qhwi::BufferDesc().setName("visibility_bounds").setHeapType(qhwi::HeapType::eUpload).setUsage(qhwi::BufferUsage_StructuredBuffer).setSize(std::size_t(instances)*32).setAutomaticBarriers(true));
            draws_[s]=device->createBuffer(qhwi::BufferDesc().setName("visibility_draws").setHeapType(qhwi::HeapType::eUpload).setUsage(qhwi::BufferUsage_StructuredBuffer).setSize(std::size_t(count)*16).setAutomaticBarriers(true));
            arguments_[s]=device->createBuffer(qhwi::BufferDesc().setName("visibility_arguments").setHeapType(qhwi::HeapType::eDefault).setUsage(qhwi::BufferUsage_RWStructuredBuffer|qhwi::BufferUsage_IndirectBuffer).setSize(std::size_t(count)*20).setAutomaticBarriers(true));
            readbacks_[s]=device->createBuffer(qhwi::BufferDesc().setName("visibility_stats").setHeapType(qhwi::HeapType::eDownload).setUsage(qhwi::BufferUsage_ByteAddressBuffer).setSize(std::size_t(count)*20).setAutomaticBarriers(true));
            queries_[s]=device->createTimerQuery();
            if(!bounds_[s]||!draws_[s]||!arguments_[s]||!readbacks_[s]||!queries_[s])return false;
        }
        return tilePipeline_&&cullPipeline_;
    }
    bool Resize(unsigned w,unsigned h,qhwi::Texture* depth,const std::array<qre::RefCountPtr<qhwi::Buffer>,2>& ids) {
        width_=w;height_=h;
        tiles_=device_->createTexture(qhwi::TextureDesc().setName("visibility_max_depth_tiles").setWidth((w+15)/16).setHeight((h+15)/16)
            .setFormat(qhwi::Format::eR32Float).setUsage(qhwi::TextureUsage_Storage|qhwi::TextureUsage_Sampled).setAutomaticBarriers(true));
        if(!tiles_)return false;
        tileSet_=device_->createDescriptorSet(qhwi::DescriptorSetDesc(tileBindings_.Get()).addTexture(0,depth).addStorageImage(0,tiles_.Get()));
        for(unsigned s=0;s<2;++s){cullSets_[s]=device_->createDescriptorSet(qhwi::DescriptorSetDesc(cullBindings_.Get()).addTexture(0,tiles_.Get())
            .addStructuredBuffer(1,bounds_[s].Get(),32).addStructuredBuffer(2,draws_[s].Get(),16)
            .addRWStructuredBuffer(0,ids[s].Get(),4).addRWStructuredBuffer(1,arguments_[s].Get(),20));if(!cullSets_[s])return false;}
        return bool(tileSet_);
    }
    bool Upload(qhwi::CommandQueue* queue,unsigned slot,std::uint64_t revision,std::span<const VisibilityBounds> bounds,std::span<const std::array<unsigned,4>> draws) {
        if(submitted_[slot]){float seconds=0;
            if(device_->getTimerQueryTimeInSec(queries_[slot].Get(),queue,false,seconds)){
                const auto* p=static_cast<const unsigned*>(readbacks_[slot]->map(0,std::size_t(count_)*20));if(!p)return false;
                for(unsigned i=0;i<count_;++i)totalKept_+=p[i*5+1];readbacks_[slot]->unmap();
                totalCandidates_+=candidates_[slot];lastMilliseconds_=seconds*1000;milliseconds_+=seconds*1000;++samples_;}
            submitted_[slot]=false;}
        candidates_[slot]=0;for(const auto& d:draws)candidates_[slot]+=d[3];
        if(revisions_[slot]!=revision){auto* p=static_cast<float*>(bounds_[slot]->map(0,bounds.size()*32));if(!p)return false;
            for(const auto& b:bounds){for(unsigned d=0;d<3;++d){p[d]=b.center[d];p[4+d]=b.extent[d];}p[3]=p[7]=0;p+=8;}
            bounds_[slot]->unmap();revisions_[slot]=revision;}
        auto* p=draws_[slot]->map(0,draws.size_bytes());if(!p)return false;std::memcpy(p,draws.data(),draws.size_bytes());draws_[slot]->unmap();return true;
    }
    void Record(qhwi::CommandList* cmd,unsigned slot,const std::array<float,16>& camera,qhwi::Texture* depth,qhwi::Buffer* ids) {
        cmd->resetTimerQueryPool(queries_[slot].Get());cmd->beginTimerQuery(queries_[slot].Get());
        const std::array<unsigned,4> settings{width_,height_,count_,0};
        cmd->setState(depth,qhwi::TextureState_ComputeShader_Sample);cmd->setState(tiles_.Get(),qhwi::TextureState_ComputeShader_StorageWrite);
        cmd->beginComputePass();cmd->bindComputePipeline(tilePipeline_.Get());cmd->bindComputeDescriptorSet(tileSet_.Get());cmd->pushComputeConstants(tileLayout_.Get(),settings.data());
        cmd->dispatch((width_+127)/128,(height_+127)/128,1,8,8,1);cmd->endComputePass();
        cmd->setState(tiles_.Get(),qhwi::TextureState_ComputeShader_Sample);cmd->setState(ids,qhwi::BufferState_ComputeShader_StorageReadWrite);
        cmd->setState(arguments_[slot].Get(),qhwi::BufferState_ComputeShader_StorageWrite);
        cmd->beginComputePass();cmd->bindComputePipeline(cullPipeline_.Get());cmd->bindComputeDescriptorSet(cullSets_[slot].Get());
        cmd->pushComputeConstants(cullLayout_.Get(),camera.data(),0);cmd->pushComputeConstants(cullLayout_.Get(),settings.data(),1);
        cmd->dispatch(count_,1,1,64,1,1);cmd->endComputePass();
        cmd->endTimerQuery(queries_[slot].Get());cmd->resolveTimerQueryData(queries_[slot].Get());
        cmd->beginTransferPass();cmd->copyBuffer(readbacks_[slot].Get(),arguments_[slot].Get());cmd->endTransferPass();submitted_[slot]=true;
        cmd->setState(ids,qhwi::BufferState_VertexShader_StorageRead);cmd->setState(arguments_[slot].Get(),qhwi::BufferState_DrawIndirect_CommandBufferRead);
    }
    qhwi::Buffer* Arguments(unsigned slot)const{return arguments_[slot].Get();}
};
}
