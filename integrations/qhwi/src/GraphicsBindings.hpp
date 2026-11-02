#pragma once
#include <qhwi/qhwi.h>
#include <cstdint>
namespace art::qhwi_adapter {
struct BindingStatistics {std::uint64_t requested=0,issued=0;};
// Scope to one native render pass; never carry state across encoder boundaries.
class GraphicsBindings {
    qhwi::CommandList* commands_;
    qhwi::GraphicsPipeline* pipeline_=nullptr;
    qhwi::DescriptorSet* descriptors_=nullptr;
    bool enabled_;BindingStatistics& stats_;
public:
    GraphicsBindings(qhwi::CommandList* commands,bool enabled,BindingStatistics& stats):commands_(commands),enabled_(enabled),stats_(stats){}
    void Reset(){pipeline_=nullptr;descriptors_=nullptr;}
    void Bind(qhwi::GraphicsPipeline* pipeline,qhwi::DescriptorSet* descriptors){
        stats_.requested+=2;
        if(!enabled_||pipeline_!=pipeline){commands_->bindGraphicsPipeline(pipeline);pipeline_=pipeline;descriptors_=nullptr;++stats_.issued;}
        if(!enabled_||descriptors_!=descriptors){commands_->bindGraphicsDescriptorSet(descriptors);descriptors_=descriptors;++stats_.issued;}
    }
};
}
