#include <art/editor/EditorModel.hpp>

namespace art::editor {
Result<void> EditorModel::CreateMaterialGrid() {
    command::Command command{next_command_++, command::CreateMaterialGridCommand{}};
    auto receipt = runtime_.Execute(command);
    if (!receipt) return Result<void>::Failure(receipt.GetError());
    hierarchy_ = receipt.Value().created_entities;
    if (!hierarchy_.empty()) selected_ = hierarchy_.front();
    return Result<void>::Success();
}
Result<void> EditorModel::SetFeature(std::string name, bool enabled) {
    return runtime_.Execute({next_command_++, command::SetFeatureCommand{std::move(name), enabled}}).HasValue()
        ? Result<void>::Success() : Result<void>::Failure(Error{ErrorCode::InvalidArgument, "Editor feature command failed"});
}
Result<void> EditorModel::Undo() { auto result = runtime_.UndoLast(); if (!result) return result; hierarchy_.clear(); selected_.reset(); return Result<void>::Success(); }
Result<scene::EntityInfo> EditorModel::InspectSelected() const {
    if (!selected_) return Result<scene::EntityInfo>::Failure(Error{ErrorCode::NotFound, "Editor selection is empty"});
    return runtime_.InspectEntity(*selected_);
}
}
