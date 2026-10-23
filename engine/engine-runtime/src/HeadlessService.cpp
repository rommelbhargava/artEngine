#include <art/engine-runtime/HeadlessService.hpp>

namespace art::engine_runtime {
HeadlessService::HeadlessService() noexcept : commands_(assets_, scene_) {}
Result<void> HeadlessService::Start() noexcept { running_ = true; return Result<void>::Success(); }
Result<void> HeadlessService::Stop() noexcept { running_ = false; return Result<void>::Success(); }
Result<command::CommandReceipt> HeadlessService::Execute(const command::Command& command) {
    if (!running_) return Result<command::CommandReceipt>::Failure(Error{ErrorCode::InvalidArgument, "Headless runtime is not running"});
    return commands_.Execute(command);
}
Result<command::CommandReceipt> HeadlessService::Replay(const command::Command& command) {
    if (!running_) return Result<command::CommandReceipt>::Failure(Error{ErrorCode::InvalidArgument, "Headless runtime is not running"});
    return commands_.Replay(command);
}
Result<void> HeadlessService::UndoLast() {
    if (!running_) return Result<void>::Failure(Error{ErrorCode::InvalidArgument, "Headless runtime is not running"});
    return commands_.UndoLast();
}
Result<HeadlessSnapshot> HeadlessService::Inspect() const {
    if (!running_) return Result<HeadlessSnapshot>::Failure(Error{ErrorCode::InvalidArgument, "Headless runtime is not running"});
    return Result<HeadlessSnapshot>::Success({scene_.Size(), assets_.Size(), commands_.UndoDepth(), commands_.PendingImports().size(), commands_.Captures().size(), scene_.Revision()});
}
Result<scene::EntityInfo> HeadlessService::InspectEntity(scene::EntityId entity) const {
    if (!running_) return Result<scene::EntityInfo>::Failure(Error{ErrorCode::InvalidArgument, "Headless runtime is not running"});
    return scene_.Inspect(entity);
}
} // namespace art::engine_runtime
