#pragma once
#include <array>
#include <art/core/Result.hpp>
#include <filesystem>
#include <vector>
namespace art::renderer {
// Linear radiance, RGBA32F, latitude-longitude (+Y north, +Z at U=.5).
struct EnvironmentImage {
    unsigned width = 0, height = 0;
    std::vector<float> pixels;
};
struct EnvironmentLighting {
    EnvironmentImage diffuse, brdf;
    std::vector<EnvironmentImage> specular;
};
Result<EnvironmentImage> LoadRadianceEnvironment(const std::filesystem::path &);
EnvironmentImage MakeStudioEnvironment();
// Startup CPU bake, independent of graphics APIs. Diffuse stores E/pi;
// specular mip roughness = mip/(mipCount-1), LUT stores split-sum A/B.
Result<EnvironmentLighting> BakeEnvironment(const EnvironmentImage &);
// Requires a validated, nonempty image and a normalized finite direction.
std::array<float, 3> SampleEnvironment(const EnvironmentImage &,
                                       std::array<float, 3> direction);
} // namespace art::renderer
