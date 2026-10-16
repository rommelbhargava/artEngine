#pragma once

#include <art/asset-core/AssetRegistry.hpp>
#include <art/core/Result.hpp>
#include <art/scene-core/Scene.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace art::command {
struct ImportCommand { std::string source_uri; };
struct CreateEntityCommand {
    std::string name;
    std::optional<scene::EntityId> parent;
    scene::Transform transform{};
};
struct CreateMaterialGridCommand {
    std::string name_prefix = "material";
    std::uint32_t rows = 5;
    std::uint32_t columns = 5;
    float spacing = 2.0F;
    std::optional<scene::MeshReference> mesh;
};
struct SetCameraCommand { scene::EntityId entity; scene::Camera camera; };
struct SetFeatureCommand { std::string feature; bool enabled = false; };
struct CaptureCommand { std::string label; };

using CommandPayload = std::variant<ImportCommand, CreateEntityCommand,
    CreateMaterialGridCommand, SetCameraCommand, SetFeatureCommand, CaptureCommand>;

// Value schema shared by CLI, MCP and future editor adapters. It does not
// reference an engine runtime, renderer, transport, or importer implementation.
struct Command {
    std::uint64_t id = 0;
    CommandPayload payload;
};

struct CommandReceipt {
    std::uint64_t id = 0;
    std::vector<scene::EntityId> created_entities;
};

// Synchronous safe-point processor. The caller owns queueing and must
// externally serialize Execute/Undo/Replay with scene and asset mutations.
class CommandProcessor {
public:
    CommandProcessor(asset::AssetRegistry& assets, scene::Scene& scene) noexcept;
    CommandProcessor(const CommandProcessor&) = delete;
    CommandProcessor& operator=(const CommandProcessor&) = delete;

    [[nodiscard]] Result<CommandReceipt> Execute(const Command& command);
    [[nodiscard]] Result<std::vector<CommandReceipt>> ExecuteTransaction(
        std::span<const Command> commands);
    [[nodiscard]] Result<void> UndoLast();
    [[nodiscard]] Result<CommandReceipt> Replay(const Command& command);
    [[nodiscard]] Result<bool> FeatureEnabled(std::string_view feature) const;
    [[nodiscard]] std::span<const std::string> PendingImports() const noexcept;
    [[nodiscard]] std::span<const std::string> Captures() const noexcept;
    [[nodiscard]] std::size_t UndoDepth() const noexcept;

private:
    struct EntityUndo { std::vector<scene::EntityId> entities; };
    struct CameraUndo { scene::EntityId entity; std::optional<scene::Camera> previous; };
    struct FeatureUndo { std::string feature; std::optional<bool> previous; };
    struct ImportUndo {};
    struct CaptureUndo {};
    using UndoPayload = std::variant<EntityUndo, CameraUndo, FeatureUndo, ImportUndo, CaptureUndo>;
    struct HistoryEntry { Command command; UndoPayload undo; };

    [[nodiscard]] Result<void> Validate(const Command& command) const;
    [[nodiscard]] Result<CommandReceipt> Apply(const Command& command);
    [[nodiscard]] Result<void> ApplyUndo(const UndoPayload& undo);
    asset::AssetRegistry& assets_;
    scene::Scene& scene_;
    std::vector<HistoryEntry> history_;
    std::vector<std::string> pending_imports_;
    std::vector<std::string> captures_;
    std::vector<std::pair<std::string, bool>> features_;
};
} // namespace art::command
