#include <qhwi/qhwi.h>
#include <fstream>
#include <vector>
#include <iostream>
#include <cmath>
#include <algorithm>
int main(int argc,char** argv) {
    if(argc!=2)return 2;
    std::ifstream input(argv[1],std::ios::binary|std::ios::ate);if(!input)return 3;
    auto size=std::size_t(input.tellg());if(!size||size%48)return 4;
    std::vector<float> data(size/4);input.seekg(0);input.read(reinterpret_cast<char*>(data.data()),size);const unsigned count=unsigned(size/48);
    qhwi::Context::Description cd;cd.setGraphicsBackend(qhwi::GraphicsBackend::eDirectX12).setDebug(true);
    auto context=qhwi::createContext(cd);if(!context)return 5;
    auto device=context->createDevice({});if(!device)return 5;auto queue=device->createCommandQueue();if(!queue)return 5;
    auto in=device->createBuffer(qhwi::BufferDesc().setSize(size).setUsage(qhwi::BufferUsage_StructuredBuffer).setAutomaticBarriers(true));
    auto out=device->createBuffer(qhwi::BufferDesc().setSize(count*16).setUsage(qhwi::BufferUsage_StructuredBuffer|qhwi::BufferUsage_UnorderedAccess).setAutomaticBarriers(true));
    auto download=device->createBuffer(qhwi::BufferDesc().setSize(count*16).setHeapType(qhwi::HeapType::eDownload).setUsage(qhwi::BufferUsage_StructuredBuffer).setAutomaticBarriers(true));
    auto bindings=device->createDescriptorSetLayout(qhwi::DescriptorSetLayoutDesc().addStructuredBuffer(0,qhwi::ShaderStage_Compute).addStorageBuffer(0,qhwi::ShaderStage_Compute));
    auto layout=device->createPipelineLayout(qhwi::PipelineLayoutDesc().addDescriptorSetLayout(bindings.Get()));
    std::ifstream shaderFile(std::string(ART_QHWI_SHADER_DIR)+"/neural_sky_check.dxil",std::ios::binary|std::ios::ate);if(!shaderFile)return 6;
    std::vector<char> bytes(std::size_t(shaderFile.tellg()));shaderFile.seekg(0);shaderFile.read(bytes.data(),bytes.size());
    auto shader=device->createShader(qhwi::ShaderDesc().setShaderType(qhwi::ShaderType::eCompute).setEntryPointName("computeMain"),bytes.data(),bytes.size());
    auto pipeline=device->createComputePipeline(qhwi::ComputePipelineDesc().setLayout(layout.Get()).setComputeShader(shader.Get()));
    auto set=device->createDescriptorSet(qhwi::DescriptorSetDesc(bindings.Get()).addStructuredBuffer(0,in.Get(),16).addStorageBuffer(0,out.Get(),16));
    if(!in||!out||!download||!pipeline||!set)return 7;
    auto c=device->createCommandList(queue.Get(),{.supportsAutomaticBarriers=true});c->begin();c->beginTransferPass();c->updateBuffer(in.Get(),0,data.data(),size);c->endTransferPass();
    c->setState(in.Get(),qhwi::BufferState_ComputeShader_StorageRead);c->setState(out.Get(),qhwi::BufferState_ComputeShader_StorageWrite);
    c->beginComputePass();c->bindComputePipeline(pipeline.Get());c->bindComputeDescriptorSet(set.Get());c->dispatch((count+63)/64,1,1,64,1,1);c->endComputePass();
    c->beginTransferPass();c->copyBuffer(download.Get(),out.Get(),{0,0,count*16ull});c->endTransferPass();c->end();qhwi::CommandList* lists[]{c.Get()};queue->executeCommandLists(1,lists);queue->waitForIdle();
    const auto* result=static_cast<const float*>(download->map(0,count*16));if(!result)return 8;
    float worst=0;bool pass=true;
    for(unsigned i=0;i<count;++i)for(unsigned k=0;k<3;++k){float expected=data[i*12+8+k],actual=result[i*4+k],error=std::abs(expected-actual)/(1+expected);worst=std::max(worst,error);if(!std::isfinite(actual)||error>.0005f)pass=false;}
    download->unmap();std::cout<<"Neural sky GPU: "<<count<<" samples; max scaled CPU/GPU error="<<worst<<"\n";return pass?0:9;
}
