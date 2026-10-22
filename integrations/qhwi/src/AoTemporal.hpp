#pragma once
#include <qhwi/qhwi.h>
#include <array>
namespace art::qhwi_adapter {
class AoTemporal {
public:
    bool Initialize(qhwi::Device* device);
    bool Resize(unsigned width,unsigned height,qhwi::Texture* spatial,qhwi::Texture* depth,qhwi::Texture* output,
        const std::array<qre::RefCountPtr<qhwi::Buffer>,2>& lighting);
    void Record(qhwi::CommandList* commands,unsigned frameSlot,const std::array<float,16>& camera,
        int mode,float radius,float strength,bool enabled,std::uint64_t geometryRevision);
    bool LastReset()const noexcept{return lastReset_;}
private:
    qhwi::Device* device_=nullptr;
    unsigned width_=0,height_=0,historyIndex_=0;
    bool valid_=false,lastReset_=true;
    int mode_=-1;float radius_=0,strength_=0;
    std::uint64_t revision_=0;
    std::array<float,16> previous_{};
    std::array<qre::RefCountPtr<qhwi::Texture>,2> history_;
    std::array<std::array<qre::RefCountPtr<qhwi::DescriptorSet>,2>,2> sets_;
    qre::RefCountPtr<qhwi::DescriptorSetLayout> bindings_;
    qre::RefCountPtr<qhwi::PipelineLayout> layout_;
    qre::RefCountPtr<qhwi::ComputePipeline> pipeline_;
};
}
