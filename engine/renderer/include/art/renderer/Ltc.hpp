#pragma once
#include <art/renderer/LocalLighting.hpp>
#include <span>
namespace art::renderer {
struct LtcLookupTables {
    std::span<const float> matrix, amplitude;
};
LtcLookupTables GetLtcLookupTables() noexcept;
// Reference evaluator for a validated packed rectangle, unit N/V and linear
// base. Distant visibility is unoccluded; range fades at the rectangle center.
std::array<float, 3> EvaluateRectangleLtc(const PackedLocalLight &,
                                          std::array<float, 3> position,
                                          std::array<float, 3> normal,
                                          std::array<float, 3> view,
                                          std::array<float, 3> base,
                                          float metallic, float roughness);
} // namespace art::renderer
