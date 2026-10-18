#pragma once
#include <filesystem>
#include <cstdint>
#include <vector>
namespace art::qhwi_adapter {
struct DecodedImage { unsigned width = 0, height = 0; std::vector<std::uint8_t> pixels; };
std::vector<DecodedImage> BuildMipChain(DecodedImage image, bool srgb, bool normalMap);
// A nonzero maximum dimension downsizes during WIC decode, before mip generation.
bool DecodeImage(const std::filesystem::path& path, DecodedImage& output, unsigned maximumDimension = 0);
}
