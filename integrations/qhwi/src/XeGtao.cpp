#include "XeGtao.hpp"
#include <cassert>
#include <algorithm>
#include <XeGTAO.h>
#include <fstream>
#include <vector>
#include <cstring>
namespace art::qhwi_adapter {
bool XeGtao::MakePass(Pass& pass,const char* name,const qhwi::DescriptorSetLayoutDesc& bindings) {
    pass.bindings=device_->createDescriptorSetLayout(bindings);if(!pass.bindings)return false;
    pass.layout=device_->createPipelineLayout(qhwi::PipelineLayoutDesc().addDescriptorSetLayout(pass.bindings.Get()));
    std::ifstream file(std::string(ART_QHWI_SHADER_DIR)+"/"+name,std::ios::binary|std::ios::ate);
    if(!file||!pass.layout)return false;
    std::vector<char> bytes(static_cast<std::size_t>(file.tellg()));file.seekg(0);file.read(bytes.data(),bytes.size());
    auto shader=device_->createShader(qhwi::ShaderDesc().setShaderType(qhwi::ShaderType::eCompute).setEntryPointName("computeMain"),bytes.data(),bytes.size());
    if(!shader)return false;
    pass.pipeline=device_->createComputePipeline(qhwi::ComputePipelineDesc().setName(name).setLayout(pass.layout.Get()).setComputeShader(shader.Get()));
    return bool(pass.pipeline);
}
bool XeGtao::Initialize(qhwi::Device* device) {
    device_=device;
    for(auto& c:constants_) {c=device->createBuffer(qhwi::BufferDesc().setName("XeGTAO constants").setSize(256)
        .setHeapType(qhwi::HeapType::eUpload).setUsage(qhwi::BufferUsage_ConstantBuffer).setAutomaticBarriers(true));if(!c)return false;}
    point_=device->createSampler(qhwi::SamplerDesc().setAllFilters(qhwi::Filter::eNearest).setAllAddressModes(qhwi::SamplerAddressMode::eClampToEdge));
    if(!point_)return false;
    const auto compute=qhwi::ShaderStage_Compute;
    if(!MakePass(encode_,"xegtao_encode.dxil",qhwi::DescriptorSetLayoutDesc().addTexture(13,compute).addStorageImage(0,compute)))return false;
    auto prefilter=qhwi::DescriptorSetLayoutDesc().addTexture(0,compute).addSampler(0,compute).addConstantBuffer(4,compute);
    for(unsigned i=0;i<5;++i)prefilter.addStorageImage(i,compute);
    if(!MakePass(prefilter_,"xegtao_prefilter.dxil",prefilter))return false;
    if(!MakePass(main_,"xegtao_main.dxil",qhwi::DescriptorSetLayoutDesc().addTexture(0,compute).addSampler(0,compute)
        .addConstantBuffer(4,compute).addStorageImage(0,compute).addStorageImage(1,compute)))return false;
    const auto denoise=qhwi::DescriptorSetLayoutDesc().addTexture(0,compute).addTexture(1,compute).addSampler(0,compute)
        .addConstantBuffer(4,compute).addStorageImage(0,compute);
    if(!MakePass(denoiseFirst_,"xegtao_denoise_first.dxil",denoise)||!MakePass(denoiseFinal_,"xegtao_denoise_final.dxil",denoise))return false;
    return MakePass(resolve_,"xegtao_resolve.dxil",qhwi::DescriptorSetLayoutDesc().addTexture(0,compute).addTexture(13,compute)
        .addConstantBuffer(3,compute).addStorageImage(0,compute));
}
bool XeGtao::Resize(unsigned width,unsigned height,qhwi::Texture* linear,qhwi::Texture* output,
    const std::array<qre::RefCountPtr<qhwi::Buffer>,2>& lighting) {
    width_=width;height_=height;
    const auto texture=[&](const char* name,qhwi::Format format,unsigned levels=1) {
        return device_->createTexture(qhwi::TextureDesc().setName(name).setWidth(width).setHeight(height).setMipLevels(levels)
            .setFormat(format).setUsage(qhwi::TextureUsage_Storage|qhwi::TextureUsage_Sampled).setAutomaticBarriers(true));
    };
    encoded_=texture("XeGTAO encoded depth",qhwi::Format::eR32Float);
    depth_=texture("XeGTAO five-level depth",qhwi::Format::eR32Float,5);
    packedA_=texture("XeGTAO visibility A",qhwi::Format::eR32Uint);packedB_=texture("XeGTAO visibility B",qhwi::Format::eR32Uint);
    edges_=texture("XeGTAO edges",qhwi::Format::eR8Unorm);
    if(!encoded_||!depth_||!packedA_||!packedB_||!edges_)return false;
    for(unsigned slot=0;slot<2;++slot) {
        encode_.sets[slot]=device_->createDescriptorSet(qhwi::DescriptorSetDesc(encode_.bindings.Get()).addTexture(13,linear).addStorageImage(0,encoded_.Get()));
        auto pre=qhwi::DescriptorSetDesc(prefilter_.bindings.Get()).addTexture(0,encoded_.Get()).addSampler(0,point_.Get()).addConstantBuffer(4,constants_[slot].Get());
        for(unsigned mip=0;mip<5;++mip)pre.addStorageImage(mip,depth_.Get(),qhwi::SubresourceRange(qhwi::Subresource{.mipSlice=static_cast<std::uint16_t>(mip)}));
        prefilter_.sets[slot]=device_->createDescriptorSet(pre);
        main_.sets[slot]=device_->createDescriptorSet(qhwi::DescriptorSetDesc(main_.bindings.Get()).addTexture(0,depth_.Get()).addSampler(0,point_.Get())
            .addConstantBuffer(4,constants_[slot].Get()).addStorageImage(0,packedA_.Get()).addStorageImage(1,edges_.Get()));
        denoiseFirst_.sets[slot]=device_->createDescriptorSet(qhwi::DescriptorSetDesc(denoiseFirst_.bindings.Get()).addTexture(0,packedA_.Get()).addTexture(1,edges_.Get())
            .addSampler(0,point_.Get()).addConstantBuffer(4,constants_[slot].Get()).addStorageImage(0,packedB_.Get()));
        denoiseFinal_.sets[slot]=device_->createDescriptorSet(qhwi::DescriptorSetDesc(denoiseFinal_.bindings.Get()).addTexture(0,packedB_.Get()).addTexture(1,edges_.Get())
            .addSampler(0,point_.Get()).addConstantBuffer(4,constants_[slot].Get()).addStorageImage(0,packedA_.Get()));
        resolve_.sets[slot]=device_->createDescriptorSet(qhwi::DescriptorSetDesc(resolve_.bindings.Get()).addTexture(0,packedA_.Get()).addTexture(13,linear)
            .addConstantBuffer(3,lighting[slot].Get()).addStorageImage(0,output));
        if(!encode_.sets[slot]||!prefilter_.sets[slot]||!main_.sets[slot]||!denoiseFirst_.sets[slot]||!denoiseFinal_.sets[slot]||!resolve_.sets[slot])return false;
    }
    return true;
}
bool XeGtao::Update(unsigned slot,const std::array<float,16>& camera,float radius) {
    XeGTAO::GTAOSettings settings;settings.Radius=radius;settings.DenoisePasses=2;
    const float near=camera[7]>0?camera[7]:.005f,far=20;
    std::array<float,16> projection{};projection[0]=1/(.75f*camera[3]);projection[5]=1/.75f;
    projection[10]=far/(far-near);projection[11]=1;projection[14]=-far*near/(far-near);
    XeGTAO::GTAOConstants constants{};
    XeGTAO::GTAOUpdateConstants(constants,width_,height_,settings,projection.data(),true,0);
    constants.DepthUnpackConsts={1,0}; // matches xegtao_encode.slang
    static_assert(sizeof(constants)==96);
    void* mapped=constants_[slot]->map(0,sizeof(constants));if(!mapped)return false;
    std::memcpy(mapped,&constants,sizeof(constants));constants_[slot]->unmap();return true;
}
void XeGtao::Dispatch(qhwi::CommandList* cmd,const Pass& pass,unsigned slot,unsigned x,unsigned y) {
    cmd->beginComputePass();cmd->bindComputePipeline(pass.pipeline.Get());cmd->bindComputeDescriptorSet(pass.sets[slot].Get());
    cmd->dispatch(x,y,1,8,8,1);cmd->endComputePass();
}
void XeGtao::Main(qhwi::CommandList* cmd,unsigned slot) {
    Dispatch(cmd,encode_,slot,(width_+7)/8,(height_+7)/8);
    Dispatch(cmd,prefilter_,slot,(width_+15)/16,(height_+15)/16);
    Dispatch(cmd,main_,slot,(width_+7)/8,(height_+7)/8);
}
void XeGtao::Denoise(qhwi::CommandList* cmd,unsigned slot) {
    Dispatch(cmd,denoiseFirst_,slot,(width_+15)/16,(height_+7)/8);
    Dispatch(cmd,denoiseFinal_,slot,(width_+15)/16,(height_+7)/8);
    Dispatch(cmd,resolve_,slot,(width_+7)/8,(height_+7)/8);
}
}
