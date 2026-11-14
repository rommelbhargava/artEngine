#include "TreeWind.hpp"
#include <iostream>
using namespace art::qhwi_adapter;
int main() {
    qhwi::Context::Description cd;cd.setGraphicsBackend(qhwi::GraphicsBackend::eDirectX12).setDebug(true);
    auto context=qhwi::createContext(cd);if(!context)return 3;
    auto device=context->createDevice({});if(!device)return 4;auto queue=device->createCommandQueue();if(!queue)return 5;
    // Cross the 1024 x 64 dispatch row boundary; leave one static vertex.
    constexpr unsigned count=65540;
    std::vector<float> rest(count*12,0);
    for(unsigned i=0;i<count;++i){rest[i*12]=float(i)*.1f;rest[i*12+1]=i<2?-.5f:.5f;rest[i*12+3]=1;rest[i*12+6]=1;rest[i*12+9]=1;}
    auto gpu=device->createBuffer(qhwi::BufferDesc().setSize(rest.size()*4).setUsage(qhwi::BufferUsage_StorageBuffer|qhwi::BufferUsage_ByteAddressBuffer).setAutomaticBarriers(true));
    auto download=device->createBuffer(qhwi::BufferDesc().setSize(rest.size()*4).setHeapType(qhwi::HeapType::eDownload).setUsage(qhwi::BufferUsage_ByteAddressBuffer).setAutomaticBarriers(true));
    if(!gpu||!download)return 6;
    auto submit=[&](qhwi::CommandList* c){c->end();qhwi::CommandList* lists[]{c};queue->executeCommandLists(1,lists);queue->waitForIdle();};
    auto upload=device->createCommandList(queue.Get(),{.supportsAutomaticBarriers=true});upload->begin();upload->beginTransferPass();upload->updateBuffer(gpu.Get(),0,rest.data(),rest.size()*4);upload->endTransferPass();submit(upload.Get());
    PbrDraw draw;draw.index_count=count-1;draw.wind_root_height={-.5f,1};std::vector<unsigned> indices(count-1);
    for(unsigned i=0;i<indices.size();++i)indices[i]=i;
    TreeWind wind;if(!wind.Initialize(device.Get(),queue.Get(),gpu.Get(),rest,12,indices,std::span(&draw,1))||wind.Count()!=count-1)return 7;
    TreeWindControls controls;controls.strength=.08f;
    auto run=[&](float time){auto c=device->createCommandList(queue.Get(),{.supportsAutomaticBarriers=true});c->begin();wind.Record(c.Get(),controls,time);c->beginTransferPass();c->copyBuffer(download.Get(),gpu.Get(),{0,0,rest.size()*4});c->endTransferPass();submit(c.Get());std::vector<float> result(rest.size());auto* p=download->map(0,rest.size()*4);if(!p)throw std::runtime_error("readback failed");std::memcpy(result.data(),p,rest.size()*4);download->unmap();return result;};
    auto a=run(1),b=run(2);
    for(unsigned i=0;i<count;++i) {
        if(a[i*12+1]!=rest[i*12+1]||b[i*12+1]!=rest[i*12+1])return 8;
        for(unsigned k=6;k<12;++k)if(a[i*12+k]!=rest[i*12+k])return 9;
    }
    for(unsigned i=0;i<2;++i)for(unsigned k=0;k<3;++k)if(a[i*12+k]!=rest[i*12+k]||b[i*12+k]!=rest[i*12+k])return 10;
    if(std::abs(a[24]-b[24])<.001f)return 11;
    if(std::memcmp(a.data()+(count-1)*12,rest.data()+(count-1)*12,48)!=0)return 12;
    if(std::abs(a[65536*12]-b[65536*12])<.001f)return 15;
    // For q=1, dx/dy=2*dx/height; transformed normal must be orthogonal.
    float derivative=2*(a[24]-rest[24]);
    if(std::abs(a[27]*derivative+a[28])>1e-5f)return 13;
    controls.enabled=false;auto off=run(3);if(off!=rest)return 14;
    std::cout<<"GPU wind: fixed roots, moving canopy, unchanged static vertices/attributes, analytic normals and exact disable restoration passed\n";
    return 0;
}
