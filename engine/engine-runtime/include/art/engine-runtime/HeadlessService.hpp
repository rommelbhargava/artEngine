#pragma once

#include <art/engine-command/CommandProcessor.hpp>
#include <art/core/Result.hpp>

#include <cstddef>
#include <cstdint>

namespace art::engine_runtime {

struct HeadlessSnapshot {
    std::size_t entity_count{0};
    std::size_t asset_count{0};
    std::size_t undo_depth{0};
    std::size_t pending_imports{0};
    std::size_t captures{0};
    std::uint64_t scene_revision{0};
};

// CPU-only composition root for CLI, MCP and editor adapters. Scene and asset
// ownership stays inside runtime; clients do not link scene-core directly.
class HeadlessService {
public:
    HeadlessService() noexcept;
    HeadlessService(const HeadlessService&) = delete;
    HeadlessService& operator=(const HeadlessService&) = delete;
    [[nodiscard]] Result<void> Start() noexcept;
    [[nodiscard]] Result<void> Stop() noexcept;
    [[nodiscard]] bool running() const noexcept { return running_; }
    [[nodiscard]] Result<command::CommandReceipt> Execute(const command::Command& command);
    [[nodiscard]] Result<command::CommandReceipt> Replay(const command::Command& command);
    [[nodiscard]] Result<void> UndoLast();
    [[nodiscard]] Result<HeadlessSnapshot> Inspect() const;
    [[nodiscard]] Result<scene::EntityInfo> InspectEntity(scene::EntityId entity) const;
private:
    asset::AssetRegistry assets_;
    scene::Scene scene_;
    command::CommandProcessor commands_;
    bool running_{false};
};

} // namespace art::engine_runtime
