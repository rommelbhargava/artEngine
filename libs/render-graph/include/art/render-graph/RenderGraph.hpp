#pragma once

#include <art/core/Result.hpp>
#include <art/rhi/Types.hpp>
#include <cstdint>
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
struct ExecutionPlan { std::vector<CompiledPass> passes; };

class RenderGraph {
public:
    [[nodiscard]] ResourceId CreateTransient(std::string name);
    [[nodiscard]] ResourceId Import(std::string name);
    [[nodiscard]] PassId AddPass(std::string name, std::vector<ResourceUse> uses, std::vector<PassId> after = {});
    [[nodiscard]] Result<ExecutionPlan> Compile() const;
private:
    struct Resource { std::string name; bool imported = false; };
    struct Pass { std::string name; std::vector<ResourceUse> uses; std::vector<PassId> after; };
    std::vector<Resource> resources_{{}};
    std::vector<Pass> passes_{{}};
};
} // namespace art::render_graph
