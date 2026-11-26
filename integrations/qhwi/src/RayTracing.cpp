#include <bit>
#include <cstdlib>
#include "RayTracing.hpp"
#include <algorithm>
#include <cstring>
#include <iostream>
#include <set>
#include <fstream>
namespace art::qhwi_adapter {
namespace {
std::vector<std::byte> ReadRayShader(const char* name) {
    std::ifstream input(std::string(ART_QHWI_SHADER_DIR)+"/"+name,std::ios::binary|std::ios::ate);
    if(!input)return {};std::vector<std::byte> bytes(std::size_t(input.tellg()));input.seekg(0);input.read(reinterpret_cast<char*>(bytes.data()),bytes.size());return bytes;
}
}
void RayTracingScene::Layout(qhwi::DescriptorSetLayoutDesc& d,qhwi::ShaderStageMask stage) {
    d.addAccelerationStructure(1,stage).addByteAddressBuffer(2,stage).addStructuredBuffer(3,stage)
        .addStructuredBuffer(4,stage).addStructuredBuffer(6,stage).addStructuredBuffer(7,stage)
        .addTextures(16,stage,texture_capacity);
}
void RayTracingScene::Bind(qhwi::DescriptorSetDesc& d)const {
    d.addAccelerationStructure(1,tlas_.Get()).addByteAddressBuffer(2,vertices_.Get())
        .addStructuredBuffer(3,indices_.Get(),4).addStructuredBuffer(4,materials_.Get(),sizeof(RtMaterial))
        .addStructuredBuffer(6,instances_.Get(),sizeof(PbrInstance)).addStructuredBuffer(7,mapping_.Get(),8);
    qre::RefCountPtr<qhwi::DescriptorSetBinding> textures;
    textures.Attach(new qhwi::DescriptorSetBinding());
    textures->initAsTextureInfos(texture_capacity,qhwi::DescriptorType::eTexture,16);
    for(unsigned i=0;i<texture_capacity;++i)textures->textureInfo(i).texture=i<textures_.size()?textures_[i]:textures_.front();
    d.bindings.push_back(textures);
}
bool RayTracingScene::Initialize(qhwi::Device* device,qhwi::CommandQueue* queue,qhwi::Buffer* vertices,qhwi::Buffer* indices,qhwi::Buffer* instances,
    unsigned stride,unsigned vertexCount,std::span<const std::uint32_t> sourceIndices,std::span<const PbrDraw> draws,std::span<const PbrInstance> transforms,
    std::span<const std::uint8_t> active,std::span<const std::array<qhwi::Texture*,5>> maps,std::span<const std::array<qhwi::Texture*,2>> thinMaps,std::uint64_t budget) {
    try {
        if(!device->supportsRayQuery()){error_="Hardware ray queries unavailable";return false;}
        windRefit_=!std::getenv("ART_WIND_AS_REBUILD");
        device_=device;queue_=queue;vertices_=vertices;indices_=indices;instances_=instances;
        std::map<std::pair<unsigned,unsigned>,unsigned> geometry;
        std::vector<qhwi::BottomLevelDescriptor> bottoms;
        std::set<unsigned> windGeometry;
        std::vector<std::uint32_t> buildIndices;
        std::vector<RtMaterial> materials;std::vector<std::array<unsigned,2>> mapping;
        std::map<qhwi::Texture*,unsigned> textureIds;
        for(unsigned draw=0;draw<draws.size();++draw) {
            const auto& source=draws[draw];RtMaterial material;
            material.info={source.first_index,unsigned(source.material[7]),source.material[10]>.5f?1u:0u,source.double_sided?1u:0u};
            const unsigned slots[]{0,1,2,4};
            for(unsigned i=0;i<4;++i) {
                auto* texture=maps[draw][slots[i]];
                auto [it,added]=textureIds.emplace(texture,unsigned(textures_.size()));
                if(added)textures_.push_back(texture);material.maps[i]=it->second;
            }
            material.factors={source.material[0],source.material[1],source.material[2],source.material[8]};
            material.emissive={source.material[4],source.material[5],source.material[6],0};material.thin=source.thin_surface;
            for(unsigned i=0;i<2;++i){auto* texture=thinMaps[draw][i];auto [it,added]=textureIds.emplace(texture,unsigned(textures_.size()));
                if(added)textures_.push_back(texture);material.thin[9+i]=std::bit_cast<float>(it->second);}
            materials.push_back(material);
            if(source.sky_geometry||source.alpha_blend||!source.index_count)continue;
            auto [it,added]=geometry.emplace(std::pair{source.first_index,source.index_count},unsigned(bottoms.size()));
            if(added) {
                if(source.first_index>sourceIndices.size()||source.index_count>sourceIndices.size()-source.first_index)
                    throw std::runtime_error("Ray geometry index range is invalid");
                const auto range=sourceIndices.subspan(source.first_index,source.index_count);
                const auto [lo,hi]=std::minmax_element(range.begin(),range.end());
                if(*hi>=vertexCount)throw std::runtime_error("Ray vertex range is invalid");
                qhwi::BottomLevelDescriptor b;
                b.triangles.vertexBuffer=vertices;b.triangles.vertexCount=*hi-*lo+1;b.triangles.vertexStride=stride;
                b.triangles.vertexOffset=std::uint64_t(*lo)*stride;
                // Prebuild sizing needs indexed geometry; the temporary rebased
                // build buffer replaces this placeholder before submission.
                b.triangles.vertexFormat=qhwi::Format::eRgb32Float;b.triangles.indexBuffer=indices;
                b.triangles.indexOffset=buildIndices.size()*4;b.triangles.indexCount=source.index_count;
                for(auto index:range)buildIndices.push_back(index-*lo);
                b.triangles.indexFormat=qhwi::IndexFormat::eUint32;bottoms.push_back(b);
            }
            if(source.wind_root_height[1]>0)windGeometry.insert(it->second);
            for(unsigned i=0;i<source.instance_count;++i) {
                const auto instance=std::size_t(source.first_instance)+i;
                if(instance>=transforms.size()||instance>=0xffffff||mapping.size()>=0xffffff)throw std::runtime_error("Ray instance range exceeds supported scene limits");
                qhwi::TopLevelDescriptor top;top.blasIndex=it->second;top.instanceID=unsigned(mapping.size());top.instanceMask=255;
                // QHWI forwards standard DXR/Vulkan instance flag bits. Bit 8
                // overrides its opaque BLAS default for alpha-tested instances.
                top.flags=source.material[7]>.5f?8u:0u;
                top_.push_back(top);mapping.push_back({draw,unsigned(instance)});
            }
        }
        if(top_.empty()||textures_.empty())throw std::runtime_error("No opaque/alpha-tested ray geometry");
        if(textures_.size()>texture_capacity)throw std::runtime_error("Ray texture table exceeds 1024 images");
        std::vector<std::max_align_t> scratch((device->getBottomLevelScratchSize(1)+sizeof(std::max_align_t)-1)/sizeof(std::max_align_t));
        std::vector<qhwi::AccelerationStructureBuildInfo> sizes;
        std::uint64_t maxScratch=0;
        for(unsigned id=0;id<bottoms.size();++id) {
            auto& b=bottoms[id];
            auto flags=windGeometry.contains(id)?qhwi::AccelerationStructureBuildFlag_AllowUpdate:qhwi::AccelerationStructureBuildFlag_None;
            auto info=device->getAccelerationStructureBuildInfo(&b,1,scratch.data(),qhwi::AccelerationStructureBuildMode::eBuild,flags);
            bytes_+=info.accelerationStructureSize;maxScratch=std::max(maxScratch,std::max(info.buildScratchSize,info.updateScratchSize));sizes.push_back(info);
        }
        const auto topSize=device->getAccelerationStructureBuildInfo(top_.size(),qhwi::AccelerationStructureBuildMode::eBuild,qhwi::AccelerationStructureBuildFlag_AllowUpdate);
        bytes_+=topSize.accelerationStructureSize+std::max(topSize.buildScratchSize,topSize.updateScratchSize)+maxScratch+mapping.size()*8+materials.size()*sizeof(RtMaterial)+top_.size()*64+buildIndices.size()*4;
        if(bytes_>budget)throw std::runtime_error("Ray acceleration structures require "+std::to_string(bytes_)+" bytes; budget="+std::to_string(budget));
        auto buffer=[&](std::size_t size,qhwi::BufferUsageMask usage){return device->createBuffer(qhwi::BufferDesc().setSize(size).setUsage(usage).setAutomaticBarriers(true));};
        materials_=buffer(materials.size()*sizeof(RtMaterial),qhwi::BufferUsage_StructuredBuffer);
        mapping_=buffer(mapping.size()*8,qhwi::BufferUsage_StructuredBuffer);
        auto buildScratch=buffer(maxScratch,qhwi::BufferUsage_StorageBuffer);
        auto buildIndexBuffer=buffer(buildIndices.size()*4,qhwi::BufferUsage_AccelerationStructureBuildSource);
        tlasScratch_=buffer(std::max(topSize.buildScratchSize,topSize.updateScratchSize),qhwi::BufferUsage_StorageBuffer);
        tlas_=device->createAccelerationStructure(qhwi::AccelerationStructureDesc().setIsTopLevel(true).setAllocationSize(topSize.accelerationStructureSize));
        if(!materials_||!mapping_||!buildScratch||!buildIndexBuffer||!tlasScratch_||!tlas_)throw std::runtime_error("Ray allocation failed");
        auto commands=device->createCommandList(queue,{.name="ray_scene_initial_build",.supportsAutomaticBarriers=true});
        commands->begin();commands->beginTransferPass();
        commands->updateBuffer(materials_.Get(),0,materials.data(),materials.size()*sizeof(RtMaterial));
        commands->updateBuffer(mapping_.Get(),0,mapping.data(),mapping.size()*8);
        commands->updateBuffer(buildIndexBuffer.Get(),0,buildIndices.data(),buildIndices.size()*4);commands->endTransferPass();
        commands->setState(buildIndexBuffer.Get(),qhwi::BufferState_ComputeShader_StorageRead);
        commands->setState(vertices,qhwi::BufferState_ComputeShader_StorageRead);commands->setState(indices,qhwi::BufferState_ComputeShader_StorageRead);
        commands->beginAccelerationStructurePass();
        for(unsigned i=0;i<bottoms.size();++i) {
            bottoms[i].triangles.indexBuffer=buildIndexBuffer.Get();
            auto as=device->createAccelerationStructure(qhwi::AccelerationStructureDesc().setAllocationSize(sizes[i].accelerationStructureSize));
            if(!as)throw std::runtime_error("BLAS allocation failed");
            commands->buildBottomLevelAccelerationStructure(as.Get(),buildScratch.Get(),&bottoms[i],1,scratch.data(),
                qhwi::AccelerationStructureBuildMode::eBuild,windGeometry.contains(i)?qhwi::AccelerationStructureBuildFlag_AllowUpdate:qhwi::AccelerationStructureBuildFlag_None);
            commands->addGlobalBarrier({.srcStages=qhwi::PipelineStage_AllCommands,.srcAccess=qhwi::AccessMode_MemoryReadWrite,
                .dstStages=qhwi::PipelineStage_AllCommands,.dstAccess=qhwi::AccessMode_MemoryReadWrite});blas_.push_back(as);
        }
        commands->endAccelerationStructurePass();commands->end();
        qhwi::CommandList* list[]{commands.Get()};queue->executeCommandLists(1,list);queue->waitForIdle();
        if(!windGeometry.empty()) {
            windBuildScratch_=buildScratch;windBuildIndices_=buildIndexBuffer;
            windCpuScratch_=scratch;
            for(unsigned id:windGeometry){windBlasIds_.push_back(id);windBottoms_.push_back(bottoms[id]);}
        }
        // Stash the CPU mapping for TLAS updates using stable draw/instance order.
        for(unsigned i=0;i<top_.size();++i)top_[i].instanceContributionToHitGroupIndex=mapping[i][1];
        if(!Rebuild(transforms,active))return false;
        std::cout<<"Wind acceleration mode: "<<(windRefit_?"refit":"rebuild")<<"\n";
        std::cout<<"Ray scene: "<<blas_.size()<<" BLAS, "<<top_.size()<<" instances, "<<bytes_<<" allocated/peak bytes\n";
        return true;
    } catch(const std::exception& e){error_=e.what();return false;}
}
void RayTracingScene::RecordWindRebuild(qhwi::CommandList* commands) {
    if(windBlasIds_.empty())return;
    commands->setState(vertices_.Get(),qhwi::BufferState_ComputeShader_StorageRead);
    commands->setState(windBuildIndices_.Get(),qhwi::BufferState_ComputeShader_StorageRead);
    auto barrier=[&]{commands->addGlobalBarrier({.srcStages=qhwi::PipelineStage_AllCommands,.srcAccess=qhwi::AccessMode_MemoryReadWrite,
        .dstStages=qhwi::PipelineStage_AllCommands,.dstAccess=qhwi::AccessMode_MemoryReadWrite});};
    barrier();commands->beginAccelerationStructurePass();
    for(unsigned i=0;i<windBlasIds_.size();++i) {
        commands->buildBottomLevelAccelerationStructure(blas_[windBlasIds_[i]].Get(),windBuildScratch_.Get(),&windBottoms_[i],1,windCpuScratch_.data(),
            windRefit_?qhwi::AccelerationStructureBuildMode::eUpdate:qhwi::AccelerationStructureBuildMode::eBuild,qhwi::AccelerationStructureBuildFlag_AllowUpdate);
        barrier();
    }
    std::vector<qhwi::AccelerationStructure*> pointers;for(auto& b:blas_)pointers.push_back(b.Get());
    commands->buildTopLevelAccelerationStructure(tlas_.Get(),nativeInstances_.Get(),tlasScratch_.Get(),top_.size(),pointers.data(),pointers.size(),
        windRefit_?qhwi::AccelerationStructureBuildMode::eUpdate:qhwi::AccelerationStructureBuildMode::eBuild,qhwi::AccelerationStructureBuildFlag_AllowUpdate);
    commands->endAccelerationStructurePass();barrier();
}
bool RayTracingScene::Rebuild(std::span<const PbrInstance> transforms,std::span<const std::uint8_t> active) {
    try {
        queue_->waitForIdle();
        std::vector<qhwi::AccelerationStructure*> pointers;for(auto& b:blas_)pointers.push_back(b.Get());
        auto entries=top_;
        for(auto& entry:entries) {
            const unsigned instance=entry.instanceContributionToHitGroupIndex;
            std::copy_n(transforms[instance].values.data(),12,entry.transform);
            entry.instanceContributionToHitGroupIndex=0;entry.instanceMask=active[instance]?255:0;
        }
        nativeInstances_=device_->createTopLevelInstanceBuffer(entries.data(),pointers.data(),entries.size());
        if(!nativeInstances_)throw std::runtime_error("Ray instance upload failed");
        auto commands=device_->createCommandList(queue_,{.name="ray_scene_tlas_build",.supportsAutomaticBarriers=true});
        commands->begin();commands->beginAccelerationStructurePass();
        commands->buildTopLevelAccelerationStructure(tlas_.Get(),nativeInstances_.Get(),tlasScratch_.Get(),entries.size(),pointers.data(),pointers.size(),qhwi::AccelerationStructureBuildMode::eBuild,qhwi::AccelerationStructureBuildFlag_AllowUpdate);
        commands->endAccelerationStructurePass();commands->addGlobalBarrier({.srcStages=qhwi::PipelineStage_AllCommands,.srcAccess=qhwi::AccessMode_MemoryReadWrite,
            .dstStages=qhwi::PipelineStage_AllCommands,.dstAccess=qhwi::AccessMode_MemoryReadWrite});commands->end();
        qhwi::CommandList* list[]{commands.Get()};queue_->executeCommandLists(1,list);queue_->waitForIdle();return true;
    } catch(const std::exception& e){error_=e.what();return false;}
}
bool RayTracingScene::InitializeLighting(qhwi::Sampler* sampler,std::array<qhwi::Texture*,3> environment,
    std::array<qhwi::Buffer*,2> fogConstants,qhwi::Texture* depth,qhwi::Texture* output,qhwi::Texture* shadow) {
    sampler_=sampler;environment_=environment;fogConstants_=fogConstants;
    auto d=qhwi::DescriptorSetLayoutDesc();Layout(d,qhwi::ShaderStage_Compute);
    d.addTexture(0,qhwi::ShaderStage_Compute).addTexture(8,qhwi::ShaderStage_Compute).addTexture(9,qhwi::ShaderStage_Compute)
        .addStorageImage(0,qhwi::ShaderStage_Compute).addSampler(0,qhwi::ShaderStage_Compute).addConstantBuffer(0,qhwi::ShaderStage_Compute);
    lightingBindings_=device_->createDescriptorSetLayout(d);
    lightingLayout_=device_->createPipelineLayout(qhwi::PipelineLayoutDesc().addDescriptorSetLayout(lightingBindings_.Get()));
    const auto bytes=ReadRayShader("ray_lighting.dxil");if(bytes.empty())return false;
    auto cs=device_->createShader(qhwi::ShaderDesc().setShaderType(qhwi::ShaderType::eCompute).setEntryPointName("computeMain"),bytes.data(),bytes.size());
    lightingPipeline_=device_->createComputePipeline(qhwi::ComputePipelineDesc().setLayout(lightingLayout_.Get()).setComputeShader(cs.Get()));
    auto fd=qhwi::DescriptorSetLayoutDesc();Layout(fd,qhwi::ShaderStage_Pixel);
    fd.addTexture(0,qhwi::ShaderStage_Pixel).addTexture(5,qhwi::ShaderStage_Pixel).addConstantBuffer(4,qhwi::ShaderStage_Pixel).addSampler(0,qhwi::ShaderStage_Pixel);
    fogBindings_=device_->createDescriptorSetLayout(fd);
    fogLayout_=device_->createPipelineLayout(qhwi::PipelineLayoutDesc().addDescriptorSetLayout(fogBindings_.Get())
        .addPushConstantRange({.shaderRegister=0,.shaderStages=qhwi::ShaderStage_Pixel,.size=80}));
    const auto vs=ReadRayShader("fog_vs.dxil"),ps=ReadRayShader("fog_rt_ps.dxil");if(vs.empty()||ps.empty())return false;
    auto vertex=device_->createShader(qhwi::ShaderDesc().setShaderType(qhwi::ShaderType::eVertex).setEntryPointName("vertexMain"),vs.data(),vs.size());
    auto pixel=device_->createShader(qhwi::ShaderDesc().setShaderType(qhwi::ShaderType::ePixel).setEntryPointName("fragmentMain"),ps.data(),ps.size());
    qhwi::BlendState blend;blend.colorAttachmentBlendStates.push_back({.enableBlend=true,.srcColorBlendFactor=qhwi::BlendFactor::eOne,
        .dstColorBlendFactor=qhwi::BlendFactor::eOneMinusSrcAlpha,.srcAlphaBlendFactor=qhwi::BlendFactor::eOne,.dstAlphaBlendFactor=qhwi::BlendFactor::eOneMinusSrcAlpha});
    fogPipeline_=device_->createGraphicsPipeline(qhwi::GraphicsPipelineDesc().setLayout(fogLayout_.Get()).setVertexShader(vertex.Get()).setPixelShader(pixel.Get())
        .setPrimitiveTopology(qhwi::PrimitiveTopology::eTriangleList).setRasterizerState({.cullMode=qhwi::CullMode::eNone})
        .setBlendState(blend).setDepthStencilState({.enableDepthTest=false,.enableDepthWrite=false})
        .setColorAttachmentFormats({qhwi::Format::eRgba8Unorm}).setDepthStencilFormat(qhwi::Format::eD32Float));
    qhwi::BlendState noBlend;noBlend.colorAttachmentBlendStates.push_back({.enableBlend=false});
    fogHalfPipeline_=device_->createGraphicsPipeline(qhwi::GraphicsPipelineDesc().setLayout(fogLayout_.Get()).setVertexShader(vertex.Get()).setPixelShader(pixel.Get())
        .setPrimitiveTopology(qhwi::PrimitiveTopology::eTriangleList).setRasterizerState({.cullMode=qhwi::CullMode::eNone})
        .setBlendState(noBlend).setDepthStencilState({.enableDepthTest=false,.enableDepthWrite=false})
        .setColorAttachmentFormats({qhwi::Format::eRgba16Float}));
    if(!lightingPipeline_||!fogPipeline_||!fogHalfPipeline_){error_="Ray pipeline creation failed";return false;}
    for(auto& buffer:lightingConstants_) {
        buffer=device_->createBuffer(qhwi::BufferDesc().setSize(256).setHeapType(qhwi::HeapType::eUpload)
            .setUsage(qhwi::BufferUsage_ConstantBuffer).setAutomaticBarriers(true));if(!buffer)return false;
    }
    return SetTargets(depth,output,shadow);
}
bool RayTracingScene::SetTargets(qhwi::Texture* depth,qhwi::Texture* output,qhwi::Texture* shadow) {
    depth_=depth;output_=output;
    for(unsigned slot=0;slot<2;++slot) {
        qhwi::DescriptorSetDesc d(lightingBindings_.Get());Bind(d);
        d.addTexture(0,depth).addTexture(8,environment_[0]).addTexture(9,environment_[1]).addSampler(0,sampler_.Get())
            .addConstantBuffer(0,lightingConstants_[slot].Get()).addStorageImage(0,output);
        lightingSets_[slot]=device_->createDescriptorSet(d);
        qhwi::DescriptorSetDesc fd(fogBindings_.Get());Bind(fd);
        fd.addTexture(0,depth).addTexture(5,shadow).addConstantBuffer(4,fogConstants_[slot]).addSampler(0,sampler_.Get());
        fogSets_[slot]=device_->createDescriptorSet(fd);
        if(!lightingSets_[slot]||!fogSets_[slot])return false;
    }
    return true;
}
bool RayTracingScene::RecordLighting(qhwi::CommandList* commands,unsigned slot,const std::array<float,64>& data,unsigned width,unsigned height) {
    auto* mapped=lightingConstants_[slot]->map(0,sizeof(data));if(!mapped)return false;
    std::memcpy(mapped,data.data(),sizeof(data));lightingConstants_[slot]->unmap();
    commands->setState(depth_,qhwi::TextureState_ComputeShader_Sample);commands->setState(output_,qhwi::TextureState_ComputeShader_StorageWrite);
    commands->beginComputePass();commands->bindComputePipeline(lightingPipeline_.Get());commands->bindComputeDescriptorSet(lightingSets_[slot].Get());
    commands->dispatch((width+7)/8,(height+7)/8,1,8,8,1);commands->endComputePass();
    commands->setState(output_,qhwi::TextureState_PixelShader_Sample);return true;
}
void RayTracingScene::BindFog(qhwi::CommandList* commands,unsigned slot,bool halfResolution) {
    commands->bindGraphicsPipeline(halfResolution?fogHalfPipeline_.Get():fogPipeline_.Get());commands->bindGraphicsDescriptorSet(fogSets_[slot].Get());
}
}
