#pragma once
#include <art/qhwi-adapter/QhwiAdapter.hpp>
#include <qhwi/qhwi.h>
#include <map>
#include "RayTracingControls.hpp"
namespace art::qhwi_adapter {
struct RtMaterial {
    std::array<std::uint32_t,4> info{},maps{};
    std::array<float,4> factors{},emissive{};
    std::array<float,12> thin{};
};
static_assert(sizeof(RtMaterial)==112);
class RayTracingScene {
public:
    static constexpr unsigned texture_capacity=1024;
    bool Initialize(qhwi::Device* device,qhwi::CommandQueue* queue,qhwi::Buffer* vertices,qhwi::Buffer* indices,qhwi::Buffer* instances,
        unsigned stride,unsigned vertexCount,std::span<const std::uint32_t> sourceIndices,std::span<const PbrDraw> draws,std::span<const PbrInstance> transforms,
        std::span<const std::uint8_t> active,std::span<const std::array<qhwi::Texture*,5>> maps,std::span<const std::array<qhwi::Texture*,2>> thinMaps,std::uint64_t budget);
    void RecordWindRebuild(qhwi::CommandList* commands);
    bool Rebuild(std::span<const PbrInstance> transforms,std::span<const std::uint8_t> active);
    bool InitializeLighting(qhwi::Sampler* sampler,std::array<qhwi::Texture*,3> environment,
        std::array<qhwi::Buffer*,2> fogConstants,qhwi::Texture* depth,qhwi::Texture* output,qhwi::Texture* shadow);
    bool SetTargets(qhwi::Texture* depth,qhwi::Texture* output,qhwi::Texture* shadow);
    bool RecordLighting(qhwi::CommandList* commands,unsigned slot,const std::array<float,64>& data,unsigned width,unsigned height);
    void BindFog(qhwi::CommandList* commands,unsigned slot,bool halfResolution=false);
    qhwi::PipelineLayout* FogLayout()const{return fogLayout_.Get();}
    static void Layout(qhwi::DescriptorSetLayoutDesc& desc,qhwi::ShaderStageMask stages);
    void Bind(qhwi::DescriptorSetDesc& desc)const;
    std::uint64_t Bytes()const{return bytes_;}
    const std::string& Error()const{return error_;}
    qhwi::AccelerationStructure* Tlas()const{return tlas_.Get();}
private:
    qhwi::Device* device_=nullptr;qhwi::CommandQueue* queue_=nullptr;
    qre::RefCountPtr<qhwi::Buffer> vertices_,indices_,instances_,materials_,mapping_,tlasScratch_,nativeInstances_;
    qre::RefCountPtr<qhwi::AccelerationStructure> tlas_;
    std::vector<qre::RefCountPtr<qhwi::AccelerationStructure>> blas_;
    std::vector<qhwi::TopLevelDescriptor> top_;
    std::vector<qhwi::BottomLevelDescriptor> windBottoms_;
    std::vector<unsigned> windBlasIds_;
    qre::RefCountPtr<qhwi::Buffer> windBuildScratch_,windBuildIndices_;
    std::vector<std::max_align_t> windCpuScratch_;
    std::vector<qhwi::Texture*> textures_;
    std::string error_;
    std::uint64_t bytes_=0;
    bool windRefit_=true;
    qre::RefCountPtr<qhwi::Sampler> sampler_;
    std::array<qhwi::Texture*,3> environment_{};
    std::array<qhwi::Buffer*,2> fogConstants_{};
    std::array<qre::RefCountPtr<qhwi::Buffer>,2> lightingConstants_;
    std::array<qre::RefCountPtr<qhwi::DescriptorSet>,2> lightingSets_,fogSets_;
    qre::RefCountPtr<qhwi::DescriptorSetLayout> lightingBindings_,fogBindings_;
    qre::RefCountPtr<qhwi::PipelineLayout> lightingLayout_,fogLayout_;
    qre::RefCountPtr<qhwi::ComputePipeline> lightingPipeline_;
    qre::RefCountPtr<qhwi::GraphicsPipeline> fogPipeline_,fogHalfPipeline_;
    qhwi::Texture* depth_=nullptr;qhwi::Texture* output_=nullptr;
};
}
