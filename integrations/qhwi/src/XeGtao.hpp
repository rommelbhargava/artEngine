#pragma once
#include <qhwi/qhwi.h>
#include <array>
namespace art::qhwi_adapter {
// Private QHWI binding for original upstream XeGTAO. Caller drains before Resize
// and waits for each frame slot before Update, just like other frame constants.
class XeGtao {
public:
    bool Initialize(qhwi::Device* device);
    bool Resize(unsigned width,unsigned height,qhwi::Texture* linearDepth,qhwi::Texture* output,
        const std::array<qre::RefCountPtr<qhwi::Buffer>,2>& lightingConstants);
    bool Update(unsigned slot,const std::array<float,16>& camera,float radius);
    void Main(qhwi::CommandList* commands,unsigned slot);
    void Denoise(qhwi::CommandList* commands,unsigned slot);
private:
    struct Pass {
        qre::RefCountPtr<qhwi::DescriptorSetLayout> bindings;
        qre::RefCountPtr<qhwi::PipelineLayout> layout;
        qre::RefCountPtr<qhwi::ComputePipeline> pipeline;
        std::array<qre::RefCountPtr<qhwi::DescriptorSet>,2> sets;
    };
    bool MakePass(Pass& pass,const char* shader,const qhwi::DescriptorSetLayoutDesc& bindings);
    void Dispatch(qhwi::CommandList* commands,const Pass& pass,unsigned slot,unsigned x,unsigned y);
    qhwi::Device* device_=nullptr;
    unsigned width_=0,height_=0;
    std::array<qre::RefCountPtr<qhwi::Buffer>,2> constants_;
    qre::RefCountPtr<qhwi::Sampler> point_;
    qre::RefCountPtr<qhwi::Texture> encoded_,depth_,packedA_,packedB_,edges_;
    Pass encode_,prefilter_,main_,denoiseFirst_,denoiseFinal_,resolve_;
};
}
