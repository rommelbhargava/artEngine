#include <art/renderer/NeuralIntegration.hpp>
#include <cassert>
#include <cmath>
int main(){using namespace art::renderer;using namespace art::neural_runtime;Runtime fallback(Provider::Hardware,{});auto feature=EvaluateNeuralFeature(fallback,0.0F);assert(feature.enabled&&feature.provider==Provider::Cpu&&std::abs(feature.logical_output-.5F)<1e-5F&&feature.total_ms>=feature.inference_ms);auto disabled=EvaluateNeuralFeature(fallback,3.0F,false);assert(!disabled.enabled&&disabled.logical_output==0.0F);auto plan=BuildNeuralFeaturePlan();assert(plan&&plan.Value().passes.size()==2&&plan.Value().passes[0].name=="Neural feature");auto off=BuildNeuralFeaturePlan(false);assert(off&&off.Value().passes.size()==1);return 0;}
