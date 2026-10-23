#pragma once

#include <art/core/Result.hpp>
#include <art/rhi/Types.hpp>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace art::render_graph {
using ResourceId = std::uint32_t;
using PassId = std::uint32_t;
constexpr ResourceId InvalidResource = 0;
constexpr PassId InvalidPass = 0;
enum class Access { Read, Write };
struct ResourceUse { ResourceId resource = InvalidResource; Access access = Access::Read; rhi::ResourceState state = rhi::ResourceState::Undefined; };
struct CompiledPass { PassId id = InvalidPass; std::string name; std::vector<PassId> dependencies; std::vector<ResourceUse> uses; };
struct ResourceLifetime { ResourceId id = InvalidResource; std::string name; bool imported = false; std::optional<rhi::BufferDesc> buffer; std::optional<rhi::TextureDesc> texture; std::size_t first_pass = 0, last_pass = 0; };
struct ExecutionPlan { std::vector<CompiledPass> passes; std::vector<ResourceLifetime> resources; };
[[nodiscard]] std::string Describe(const ExecutionPlan& plan);

class RenderGraph {
public:
    [[nodiscard]] ResourceId CreateTransient(std::string name);
    [[nodiscard]] ResourceId CreateTransientBuffer(std::string name, rhi::BufferDesc description);
    [[nodiscard]] ResourceId CreateTransientTexture(std::string name, rhi::TextureDesc description);
    [[nodiscard]] ResourceId Import(std::string name);
    [[nodiscard]] PassId AddPass(std::string name, std::vector<ResourceUse> uses, std::vector<PassId> after = {});
    [[nodiscard]] Result<void> AddDependency(PassId pass, PassId after);
    [[nodiscard]] Result<ExecutionPlan> Compile() const;
private:
    struct Resource { std::string name; bool imported = false; std::optional<rhi::BufferDesc> buffer; std::optional<rhi::TextureDesc> texture; };
    struct Pass { std::string name; std::vector<ResourceUse> uses; std::vector<PassId> after; };
    std::vector<Resource> resources_{{}};
    std::vector<Pass> passes_{{}};
};
} // namespace art::render_graph
