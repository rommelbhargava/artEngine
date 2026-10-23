#pragma once
#include <art/neural-runtime/Interop.hpp>
#include <art/render-graph/RenderGraph.hpp>
#include <art/core/Result.hpp>
#include <chrono>
namespace art::renderer {
struct NeuralFeatureResult { float logical_output{}; neural_runtime::Provider provider{}; double inference_ms{}; double total_ms{}; bool enabled{}; };
inline NeuralFeatureResult EvaluateNeuralFeature(const neural_runtime::Runtime& runtime,float input,bool enabled=true){
    const auto begin=std::chrono::steady_clock::now();
    if(!enabled)return {0.0F,runtime.provider(),0.0,0.0,false};
    const auto result=runtime.run({{1},{input}}); const auto end=std::chrono::steady_clock::now();
    const float output=result.output.values.empty()?0.0F:result.output.values.front();
    return {output,result.provider,result.milliseconds,std::chrono::duration<double,std::milli>(end-begin).count(),true};
}
inline art::Result<render_graph::ExecutionPlan> BuildNeuralFeaturePlan(bool enabled=true){
    render_graph::RenderGraph graph; const auto color=graph.Import("viewer-color");
    if(enabled){const auto input=graph.Import("neural-input");const auto output=graph.CreateTransient("neural-logical-output");(void)graph.AddPass("Neural feature",{{input,render_graph::Access::Read,rhi::ResourceState::ShaderRead},{output,render_graph::Access::Write,rhi::ResourceState::ShaderWrite}});(void)graph.AddPass("PBR scene",{{output,render_graph::Access::Read,rhi::ResourceState::ShaderRead},{color,render_graph::Access::Write,rhi::ResourceState::ColorAttachment}});}
    else (void)graph.AddPass("PBR scene",{{color,render_graph::Access::Write,rhi::ResourceState::ColorAttachment}});
    return graph.Compile();
}
}
