#include "NativeCapabilities.hpp"
#include <algorithm>
#include <sstream>
#include <iomanip>
#include <fstream>
#include <array>
#include <cstring>
namespace art::qhwi_adapter {
namespace {
const NativeFormatSupport* Find(const BackendCapabilities& c,const char* name) {
    const auto it=std::find_if(c.formats.begin(),c.formats.end(),[&](const auto& f){return f.name==name;});
    return it==c.formats.end()?nullptr:&*it;
}
bool SampledStorage(const BackendCapabilities& c,const char* name) {
    const auto* f=Find(c,name);return f&&f->sampled&&f->storage;
}
std::string JsonString(const std::string& value) {
    std::ostringstream out;out<<'"';
    for(unsigned char c:value) {
        if(c=='"'||c=='\\')out<<'\\'<<char(c);
        else if(c<32)out<<"\\u"<<std::hex<<std::setw(4)<<std::setfill('0')<<unsigned(c);
        else out<<char(c);
    }
    out<<'"';return out.str();
}
}
bool BackendCapabilities::SupportsSharedDepth()const noexcept {
    const auto* linear=Find(*this,"R32Float");const auto* depth=Find(*this,"D32Float");
    return graphics_queue&&linear&&linear->color_attachment&&linear->sampled&&depth&&depth->depth_attachment;
}
bool BackendCapabilities::SupportsXeGtao()const noexcept {
    const auto* depth=Find(*this,"R32Float");const auto* packed=Find(*this,"R32Uint");const auto* edges=Find(*this,"R8Unorm");
    return SupportsSharedDepth()&&compute_on_graphics_queue&&SampledStorage(*this,"R32Float")&&
        SampledStorage(*this,"R32Uint")&&SampledStorage(*this,"R8Unorm")&&SampledStorage(*this,"RGBA32Float")&&
        depth->sample_operation&&depth->gather_operation&&
        (integer_gather_tested?integer_gather_execution_validated:packed->gather_operation)&&edges->gather_operation;
}
BackendCapabilities ReadNativeCapabilities(qhwi::Device& device,bool graphicsQueue) {
    BackendCapabilities c;c.graphics_queue=graphicsQueue;
    // D3D12 direct queues support compute dispatch; no separate compute queue is
    // exposed by artEngine's current shared bridge.
    c.compute_on_graphics_queue=graphicsQueue&&device.getGraphicsBackend()==qhwi::GraphicsBackend::eDirectX12;
    c.ray_queries=device.supportsRayQuery();c.ray_pipelines=device.supportsRayPipelines();
    c.mesh_shaders=device.supportsMeshShaders();c.shader_float16=device.getFeatures().supportsShaderFloat16();
    c.max_texture_dimension_2d=device.getLimits().maxTextureDimension2D;c.dedicated_video_bytes=device.getDedicatedVideoMemory();
    for(const auto& [name,format]:{std::pair{"RGBA8Unorm",qhwi::Format::eRgba8Unorm},
        {"D32Float",qhwi::Format::eD32Float},{"R32Float",qhwi::Format::eR32Float},
        {"R32Uint",qhwi::Format::eR32Uint},{"R8Unorm",qhwi::Format::eR8Unorm},{"RGBA32Float",qhwi::Format::eRgba32Float}}) {
        const auto mask=device.queryFormatSupport(format);
        c.formats.push_back({name,bool(mask&qhwi::FormatSupport_SampledImage),bool(mask&qhwi::FormatSupport_StorageImage),
            bool(mask&qhwi::FormatSupport_ColorAttachment),bool(mask&qhwi::FormatSupport_DepthStencilAttachment),
            bool(mask&qhwi::FormatSupport_ShaderSample),bool(mask&qhwi::FormatSupport_ShaderGather)});
    }
    return c;
}
void ProbeNativeCapabilities(qhwi::Device& device,qhwi::CommandQueue& queue,BackendCapabilities& c) {
    if(!c.compute_on_graphics_queue||!SampledStorage(c,"R32Uint"))return;
    const auto texture=[&](unsigned h){return device.createTexture(qhwi::TextureDesc().setWidth(4).setHeight(h)
        .setFormat(qhwi::Format::eR32Uint).setUsage(qhwi::TextureUsage_Storage|qhwi::TextureUsage_Sampled).setAutomaticBarriers(true));};
    auto input=texture(4),output=texture(1);
    auto sampler=device.createSampler(qhwi::SamplerDesc().setAllFilters(qhwi::Filter::eNearest).setAllAddressModes(qhwi::SamplerAddressMode::eClampToEdge));
    auto download=device.createBuffer(qhwi::BufferDesc().setSize(256).setHeapType(qhwi::HeapType::eDownload)
        .setUsage(qhwi::BufferUsage_ByteAddressBuffer).setAutomaticBarriers(true));
    if(!input||!output||!sampler||!download)return;
    std::array<qre::RefCountPtr<qhwi::DescriptorSetLayout>,2> bindings;
    std::array<qre::RefCountPtr<qhwi::PipelineLayout>,2> layouts;
    std::array<qre::RefCountPtr<qhwi::ComputePipeline>,2> pipelines;
    std::array<qre::RefCountPtr<qhwi::DescriptorSet>,2> sets;
    for(unsigned i=0;i<2;++i) {
        auto desc=qhwi::DescriptorSetLayoutDesc().addStorageImage(0,qhwi::ShaderStage_Compute);
        if(i)desc.addTexture(0,qhwi::ShaderStage_Compute).addSampler(0,qhwi::ShaderStage_Compute);
        bindings[i]=device.createDescriptorSetLayout(desc);if(!bindings[i])return;
        layouts[i]=device.createPipelineLayout(qhwi::PipelineLayoutDesc().addDescriptorSetLayout(bindings[i].Get()));if(!layouts[i])return;
        const char* fileName=i?"integer_gather_probe.dxil":"integer_gather_initialize.dxil";
        std::ifstream file(std::string(ART_QHWI_SHADER_DIR)+"/"+fileName,std::ios::binary|std::ios::ate);if(!file)return;
        std::vector<char> bytes(static_cast<std::size_t>(file.tellg()));file.seekg(0);file.read(bytes.data(),bytes.size());
        auto shader=device.createShader(qhwi::ShaderDesc().setShaderType(qhwi::ShaderType::eCompute)
            .setEntryPointName(i?"computeMain":"initializeMain"),bytes.data(),bytes.size());if(!shader)return;
        pipelines[i]=device.createComputePipeline(qhwi::ComputePipelineDesc().setLayout(layouts[i].Get()).setComputeShader(shader.Get()));if(!pipelines[i])return;
        auto set=qhwi::DescriptorSetDesc(bindings[i].Get()).addStorageImage(0,i?output.Get():input.Get());
        if(i)set.addTexture(0,input.Get()).addSampler(0,sampler.Get());
        sets[i]=device.createDescriptorSet(set);if(!sets[i])return;
    }
    auto commands=device.createCommandList(&queue,{.name="integer_gather_probe",.supportsAutomaticBarriers=true});
    auto fence=device.createFence(qhwi::FenceState_Unsignaled);if(!commands||!fence)return;
    commands->begin();
    for(unsigned i=0;i<2;++i) {
        commands->beginComputePass();commands->bindComputePipeline(pipelines[i].Get());commands->bindComputeDescriptorSet(sets[i].Get());
        commands->dispatch(1,1,1,i?1:4,i?1:4,1);commands->endComputePass();
    }
    commands->setState(output.Get(),qhwi::TextureState_Transfer_Src);
    commands->beginTransferPass();commands->copyTextureToBuffer(download.Get(),output.Get());commands->endTransferPass();commands->end();
    qhwi::CommandList* lists[]{commands.Get()};queue.executeCommandLists(1,lists,fence.Get());c.integer_gather_tested=true;
    if(fence->wait().code!=qhwi::ResultCode::eSuccess){queue.waitForIdle();return;}
    const void* mapped=download->map(0,256);if(!mapped)return;
    const std::array<std::uint32_t,4> expected{9,10,6,5};
    c.integer_gather_execution_validated=std::memcmp(mapped,expected.data(),sizeof(expected))==0;download->unmap();
    queue.reclaimResources();
}
Result<BackendCapabilities> QueryBackendCapabilities(bool debug) {
    auto context=qhwi::createContext(qhwi::ContextDesc().setGraphicsBackend(qhwi::GraphicsBackend::eDirectX12).setDebug(debug));
    if(!context)return Result<BackendCapabilities>::Failure(Error{ErrorCode::Unsupported,"QHWI context creation failed"});
    auto device=context->createDevice({});
    if(!device)return Result<BackendCapabilities>::Failure(Error{ErrorCode::Unsupported,"QHWI device creation failed"});
    auto queue=device->createCommandQueue();
    if(!queue)return Result<BackendCapabilities>::Failure(Error{ErrorCode::Unsupported,"QHWI graphics queue creation failed"});
    auto c=ReadNativeCapabilities(*device.Get(),true);ProbeNativeCapabilities(*device.Get(),*queue.Get(),c);
    return Result<BackendCapabilities>::Success(std::move(c));
}
std::string DescribeCapabilities(const BackendCapabilities& c) {
    std::ostringstream out;out<<std::boolalpha;
    out<<"{\n  \"schema_version\": 1,\n  \"backend\": \"QHWI D3D12\",\n  \"native_device\": {\n"
        <<"    \"graphics_queue\": "<<c.graphics_queue<<",\n    \"compute_on_graphics_queue\": "<<c.compute_on_graphics_queue
        <<",\n    \"ray_queries\": "<<c.ray_queries<<",\n    \"ray_pipelines\": "<<c.ray_pipelines
        <<",\n    \"mesh_shaders\": "<<c.mesh_shaders<<",\n    \"shader_float16\": "<<c.shader_float16
        <<",\n    \"max_texture_dimension_2d\": "<<c.max_texture_dimension_2d
        <<",\n    \"dedicated_video_bytes\": "<<(c.dedicated_video_bytes?std::to_string(c.dedicated_video_bytes):"null")<<"\n  },\n  \"formats\": [\n";
    for(std::size_t i=0;i<c.formats.size();++i) {
        const auto& f=c.formats[i];
        out<<"    {\"name\": "<<JsonString(f.name)<<", \"shader_read\": "<<f.sampled<<", \"storage_write\": "<<f.storage
            <<", \"color_attachment\": "<<f.color_attachment<<", \"depth_attachment\": "<<f.depth_attachment
            <<", \"sample_operation\": "<<f.sample_operation<<", \"gather_operation\": "<<f.gather_operation<<"}"
            <<(i+1<c.formats.size()?",":"")<<"\n";
    }
    out<<"  ],\n  \"execution_checks\": {\n    \"integer_gather_tested\": "<<c.integer_gather_tested
        <<",\n    \"integer_gather_passed\": "<<c.integer_gather_execution_validated<<"\n  },\n  \"viewer\": {\n    \"shared_depth\": "<<c.SupportsSharedDepth()<<",\n    \"xegtao\": "<<c.SupportsXeGtao()
        <<",\n    \"ddgi\": false,\n    \"diffuse_gi_fallback\": \"IBL\",\n"
        <<"    \"ddgi_reason\": \"Acceleration-structure/ray-query execution and streamed probe residency are not integrated\"\n  },\n"
        <<"  \"shared_rhi_bridge\": {\n    \"textures\": false,\n    \"ray_queries\": false,\n    \"separate_compute_queue\": false\n  }\n}\n";
    return out.str();
}
}
