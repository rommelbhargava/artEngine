#include <art/engine-command/CommandProcessor.hpp>

#include <cmath>
#include <type_traits>
#include <utility>

namespace art::command {
namespace {
bool Finite(float value) { return std::isfinite(value); }
bool Finite(const scene::Vec3& value) { return Finite(value.x) && Finite(value.y) && Finite(value.z); }
bool ValidTransform(const scene::Transform& value) {
    return Finite(value.translation) && Finite(value.scale) && Finite(value.rotation.x) &&
        Finite(value.rotation.y) && Finite(value.rotation.z) && Finite(value.rotation.w);
}
Error Invalid(const char* message) { return Error(ErrorCode::InvalidArgument, message); }
}

CommandProcessor::CommandProcessor(asset::AssetRegistry& assets, scene::Scene& scene) noexcept
    : assets_(assets), scene_(scene) {}

Result<void> CommandProcessor::Validate(const Command& command) const {
    if (command.id == 0) return Result<void>::Failure(Invalid("Command id must be non-zero"));
    return std::visit([this](const auto& payload) -> Result<void> {
        using T = std::decay_t<decltype(payload)>;
        if constexpr (std::is_same_v<T, ImportCommand>) {
            if (payload.source_uri.empty()) return Result<void>::Failure(Invalid("Import source URI cannot be empty"));
        } else if constexpr (std::is_same_v<T, CreateEntityCommand>) {
            if (payload.name.empty()) return Result<void>::Failure(Invalid("Entity name cannot be empty"));
            if (!ValidTransform(payload.transform)) return Result<void>::Failure(Invalid("Entity transform must be finite"));
            if (payload.parent && !scene_.Contains(*payload.parent))
                return Result<void>::Failure(Error(ErrorCode::NotFound, "Entity parent is missing or foreign"));
        } else if constexpr (std::is_same_v<T, CreateMaterialGridCommand>) {
            if (payload.name_prefix.empty() || payload.rows == 0 || payload.columns == 0 ||
                payload.rows > 128 || payload.columns > 128 || !Finite(payload.spacing) || payload.spacing <= 0.0F)
                return Result<void>::Failure(Invalid("Material grid dimensions, prefix and spacing are invalid"));
        } else if constexpr (std::is_same_v<T, SetCameraCommand>) {
            if (!scene_.Contains(payload.entity)) return Result<void>::Failure(Error(ErrorCode::NotFound, "Camera entity is missing or foreign"));
            if (!Finite(payload.camera.vertical_fov_radians) || !Finite(payload.camera.near_clip) ||
                !Finite(payload.camera.far_clip) || payload.camera.near_clip <= 0.0F ||
                payload.camera.far_clip <= payload.camera.near_clip)
                return Result<void>::Failure(Invalid("Camera clip values are invalid"));
        } else if constexpr (std::is_same_v<T, SetFeatureCommand>) {
            if (payload.feature.empty()) return Result<void>::Failure(Invalid("Feature name cannot be empty"));
        } else if constexpr (std::is_same_v<T, CaptureCommand>) {
            if (payload.label.empty()) return Result<void>::Failure(Invalid("Capture label cannot be empty"));
        }
        return Result<void>::Success();
    }, command.payload);
}

Result<CommandReceipt> CommandProcessor::Execute(const Command& command) {
    auto valid = Validate(command);
    if (!valid) return Result<CommandReceipt>::Failure(std::move(valid).GetError());
    return Apply(command);
}

Result<CommandReceipt> CommandProcessor::Apply(const Command& command) {
    CommandReceipt receipt{command.id};
    auto result = std::visit([this, &command, &receipt](const auto& payload) -> Result<void> {
        using T = std::decay_t<decltype(payload)>;
        if constexpr (std::is_same_v<T, ImportCommand>) {
            pending_imports_.push_back(payload.source_uri);
            history_.push_back({command, ImportUndo{}});
        } else if constexpr (std::is_same_v<T, CreateEntityCommand>) {
            auto entity = scene_.CreateEntity(payload.name);
            if (!entity) return Result<void>::Failure(std::move(entity).GetError());
            if (payload.parent) {
                auto parented = scene_.SetParent(entity.Value(), payload.parent);
                if (!parented) { (void)scene_.DestroyEntity(entity.Value()); return parented; }
            }
            auto transformed = scene_.SetLocalTransform(entity.Value(), payload.transform);
            if (!transformed) { (void)scene_.DestroyEntity(entity.Value()); return transformed; }
            receipt.created_entities.push_back(entity.Value());
            history_.push_back({command, EntityUndo{receipt.created_entities}});
        } else if constexpr (std::is_same_v<T, CreateMaterialGridCommand>) {
            EntityUndo undo;
            for (std::uint32_t row = 0; row < payload.rows; ++row) for (std::uint32_t column = 0; column < payload.columns; ++column) {
                auto entity = scene_.CreateEntity(payload.name_prefix + "-" + std::to_string(row) + "-" + std::to_string(column));
                if (!entity) { (void)ApplyUndo(undo); return Result<void>::Failure(std::move(entity).GetError()); }
                const scene::Transform transform{scene::Vec3{payload.spacing * static_cast<float>(column), 0.0F, payload.spacing * static_cast<float>(row)}};
                auto transformed = scene_.SetLocalTransform(entity.Value(), transform);
                if (!transformed) { (void)scene_.DestroyEntity(entity.Value()); (void)ApplyUndo(undo); return transformed; }
                if (payload.mesh) {
                    auto mesh = scene_.SetMesh(entity.Value(), payload.mesh);
                    if (!mesh) { (void)scene_.DestroyEntity(entity.Value()); (void)ApplyUndo(undo); return mesh; }
                }
                undo.entities.push_back(entity.Value()); receipt.created_entities.push_back(entity.Value());
            }
            history_.push_back({command, std::move(undo)});
        } else if constexpr (std::is_same_v<T, SetCameraCommand>) {
            auto inspected = scene_.Inspect(payload.entity);
            if (!inspected) return Result<void>::Failure(std::move(inspected).GetError());
            auto set = scene_.SetCamera(payload.entity, payload.camera);
            if (!set) return set;
            history_.push_back({command, CameraUndo{payload.entity, inspected.Value().camera}});
        } else if constexpr (std::is_same_v<T, SetFeatureCommand>) {
            std::optional<bool> previous;
            for (const auto& item : features_) if (item.first == payload.feature) previous = item.second;
            if (previous.has_value()) {
                for (auto& item : features_)
                    if (item.first == payload.feature) item.second = payload.enabled;
            } else {
                features_.push_back({payload.feature, payload.enabled});
            }
            history_.push_back({command, FeatureUndo{payload.feature, previous}});
        } else if constexpr (std::is_same_v<T, CaptureCommand>) {
            captures_.push_back(payload.label);
            history_.push_back({command, CaptureUndo{}});
        }
        return Result<void>::Success();
    }, command.payload);
    if (!result) return Result<CommandReceipt>::Failure(std::move(result).GetError());
    return Result<CommandReceipt>::Success(std::move(receipt));
}

Result<void> CommandProcessor::ApplyUndo(const UndoPayload& undo) {
    return std::visit([this](const auto& action) -> Result<void> {
        using T = std::decay_t<decltype(action)>;
        if constexpr (std::is_same_v<T, EntityUndo>) {
            for (auto entity = action.entities.rbegin(); entity != action.entities.rend(); ++entity) {
                auto result = scene_.DestroyEntity(*entity); if (!result) return result;
            }
        } else if constexpr (std::is_same_v<T, CameraUndo>) {
            return scene_.SetCamera(action.entity, action.previous);
        } else if constexpr (std::is_same_v<T, FeatureUndo>) {
            for (auto item = features_.begin(); item != features_.end(); ++item) if (item->first == action.feature) {
                if (action.previous) item->second = *action.previous; else features_.erase(item);
                break;
            }
        } else if constexpr (std::is_same_v<T, ImportUndo>) {
            pending_imports_.pop_back();
        } else if constexpr (std::is_same_v<T, CaptureUndo>) {
            captures_.pop_back();
        }
        return Result<void>::Success();
    }, undo);
}

Result<void> CommandProcessor::UndoLast() {
    if (history_.empty()) return Result<void>::Failure(Error(ErrorCode::NotFound, "No command is available to undo"));
    auto undone = ApplyUndo(history_.back().undo);
    if (!undone) return undone;
    history_.pop_back();
    return Result<void>::Success();
}

Result<std::vector<CommandReceipt>> CommandProcessor::ExecuteTransaction(std::span<const Command> commands) {
    for (const auto& command : commands) { auto valid = Validate(command); if (!valid) return Result<std::vector<CommandReceipt>>::Failure(std::move(valid).GetError()); }
    std::vector<CommandReceipt> receipts;
    for (const auto& command : commands) {
        auto receipt = Apply(command);
        if (!receipt) { while (!receipts.empty()) { (void)UndoLast(); receipts.pop_back(); } return Result<std::vector<CommandReceipt>>::Failure(std::move(receipt).GetError()); }
        receipts.push_back(std::move(receipt).Value());
    }
    return Result<std::vector<CommandReceipt>>::Success(std::move(receipts));
}
Result<CommandReceipt> CommandProcessor::Replay(const Command& command) { return Execute(command); }
Result<bool> CommandProcessor::FeatureEnabled(std::string_view feature) const {
    for (const auto& item : features_)
        if (std::string_view(item.first) == feature) return Result<bool>::Success(item.second);
    return Result<bool>::Failure(Error(ErrorCode::NotFound, "Feature has no requested state"));
}
std::span<const std::string> CommandProcessor::PendingImports() const noexcept { return pending_imports_; }
std::span<const std::string> CommandProcessor::Captures() const noexcept { return captures_; }
std::size_t CommandProcessor::UndoDepth() const noexcept { return history_.size(); }
} // namespace art::command
