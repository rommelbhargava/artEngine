#pragma once

#include <art/engine-runtime/HeadlessService.hpp>

#include <optional>
#include <vector>

namespace art::editor {

// Minimal editor-facing model. It owns no renderer objects; all edits go
// through the same runtime command façade used by CLI and MCP.
class EditorModel {
public:
    explicit EditorModel(engine_runtime::HeadlessService& runtime) : runtime_(runtime) {}
    [[nodiscard]] Result<void> CreateMaterialGrid();
    [[nodiscard]] Result<void> SetFeature(std::string name, bool enabled);
    [[nodiscard]] Result<void> Undo();
    [[nodiscard]] Result<scene::EntityInfo> InspectSelected() const;
    [[nodiscard]] std::span<const scene::EntityId> Hierarchy() const noexcept { return hierarchy_; }
    void Select(std::optional<scene::EntityId> entity) noexcept { selected_ = entity; }
private:
    engine_runtime::HeadlessService& runtime_;
    std::vector<scene::EntityId> hierarchy_;
    std::optional<scene::EntityId> selected_;
    std::uint64_t next_command_{1};
};
}
