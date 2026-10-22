#include "AoTemporal.hpp"
#include <fstream>
#include <vector>
#include <algorithm>
#include <cmath>
namespace art::qhwi_adapter {
bool AoTemporal::Initialize(qhwi::Device* device) {
    device_=device;
    bindings_=device->createDescriptorSetLayout(qhwi::DescriptorSetLayoutDesc().addTexture(0,qhwi::ShaderStage_Compute)
        .addTexture(1,qhwi::ShaderStage_Compute).addTexture(13,qhwi::ShaderStage_Compute)
        .addConstantBuffer(3,qhwi::ShaderStage_Compute).addStorageImage(0,qhwi::ShaderStage_Compute).addStorageImage(1,qhwi::ShaderStage_Compute));
    if(!bindings_)return false;
    layout_=device->createPipelineLayout(qhwi::PipelineLayoutDesc().addDescriptorSetLayout(bindings_.Get())
        .addPushConstantRange({.shaderRegister=0,.shaderStages=qhwi::ShaderStage_Compute,.size=64})
        .addPushConstantRange({.shaderRegister=4,.shaderStages=qhwi::ShaderStage_Compute,.size=80}));
    std::ifstream file(std::string(ART_QHWI_SHADER_DIR)+"/ao_temporal.dxil",std::ios::binary|std::ios::ate);
    if(!file||!layout_)return false;
    std::vector<char> bytes(static_cast<std::size_t>(file.tellg()));file.seekg(0);file.read(bytes.data(),bytes.size());
    auto shader=device->createShader(qhwi::ShaderDesc().setShaderType(qhwi::ShaderType::eCompute).setEntryPointName("computeMain"),bytes.data(),bytes.size());
    if(!shader)return false;
    pipeline_=device->createComputePipeline(qhwi::ComputePipelineDesc().setName("AO history reprojection").setLayout(layout_.Get()).setComputeShader(shader.Get()));
    return bool(pipeline_);
}
bool AoTemporal::Resize(unsigned w,unsigned h,qhwi::Texture* spatial,qhwi::Texture* depth,qhwi::Texture* output,
    const std::array<qre::RefCountPtr<qhwi::Buffer>,2>& lighting) {
    width_=w;height_=h;valid_=false;historyIndex_=0;
    for(auto& texture:history_){texture=device_->createTexture(qhwi::TextureDesc().setName("AO reprojected history").setWidth(w).setHeight(h)
        .setFormat(qhwi::Format::eRgba32Float).setUsage(qhwi::TextureUsage_Storage|qhwi::TextureUsage_Sampled).setAutomaticBarriers(true));if(!texture)return false;}
    for(unsigned history=0;history<2;++history)for(unsigned slot=0;slot<2;++slot) {
        sets_[history][slot]=device_->createDescriptorSet(qhwi::DescriptorSetDesc(bindings_.Get()).addTexture(0,spatial)
            .addTexture(1,history_[history].Get()).addTexture(13,depth).addConstantBuffer(3,lighting[slot].Get())
            .addStorageImage(0,output).addStorageImage(1,history_[1-history].Get()));
        if(!sets_[history][slot])return false;
    }
    return true;
}
void AoTemporal::Record(qhwi::CommandList* commands,unsigned slot,const std::array<float,16>& camera,
    int mode,float radius,float strength,bool enabled,std::uint64_t revision) {
    float travel=0,facing=0;
    for(unsigned d=0;d<3;++d){const float diff=camera[d]-previous_[d];travel+=diff*diff;facing+=camera[12+d]*previous_[12+d];}
    lastReset_=!valid_||!enabled||mode!=mode_||radius!=radius_||strength!=strength_||revision!=revision_||
        std::sqrt(travel)>std::max(.15f,radius*2)||facing<.95f;
    std::array<float,20> previous{};std::copy(previous_.begin(),previous_.end(),previous.begin());
    previous[16]=lastReset_?0.f:1.f;previous[17]=.85f;previous[18]=radius;
    commands->beginComputePass();commands->bindComputePipeline(pipeline_.Get());commands->bindComputeDescriptorSet(sets_[historyIndex_][slot].Get());
    commands->pushComputeConstants(layout_.Get(),camera.data(),0);commands->pushComputeConstants(layout_.Get(),previous.data(),1);
    commands->dispatch((width_+7)/8,(height_+7)/8,1,8,8,1);commands->endComputePass();
    historyIndex_=1-historyIndex_;previous_=camera;mode_=mode;radius_=radius;strength_=strength;revision_=revision;valid_=enabled;
}
}
