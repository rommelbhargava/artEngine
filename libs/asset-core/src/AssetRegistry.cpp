#include <art/asset-core/AssetRegistry.hpp>

#include <algorithm>
#include <functional>
#include <utility>

namespace art::asset {
struct AssetRegistry::Entry {
    AssetDesc description;
    AssetState state = AssetState::Registered;
    std::vector<AssetId> dependencies;
    std::vector<std::byte> payload;
    Error error{ErrorCode::InvalidArgument};
    bool has_error = false;
};

namespace {
std::string Label(AssetId id) {
    return std::to_string(id.domain) + ":" + std::to_string(id.index) + ":" +
        std::to_string(id.generation);
}
Result<void> InvalidState(const char* message, AssetId id) {
    return Result<void>::Failure(Error(ErrorCode::InvalidArgument, message,
        {{"asset", Label(id)}}));
}
}

AssetRegistry::AssetRegistry() noexcept : domain_(detail::AllocateHandleDomain()) {}
AssetRegistry::~AssetRegistry() = default;

bool AssetRegistry::Contains(AssetId asset) const noexcept {
    return domain_ != 0 && asset.domain == domain_ && asset.generation == 1 &&
        asset.index < entries_.size();
}

std::size_t AssetRegistry::Size() const noexcept { return entries_.size(); }

Result<AssetRegistry::Entry*> AssetRegistry::Resolve(AssetId asset) {
    if (!Contains(asset))
        return Result<Entry*>::Failure(Error(ErrorCode::NotFound, "Asset is missing or belongs to another registry",
            {{"asset", Label(asset)}, {"registry_domain", std::to_string(domain_)}}));
    return Result<Entry*>::Success(&entries_[asset.index]);
}

Result<const AssetRegistry::Entry*> AssetRegistry::Resolve(AssetId asset) const {
    if (!Contains(asset))
        return Result<const Entry*>::Failure(Error(ErrorCode::NotFound, "Asset is missing or belongs to another registry",
            {{"asset", Label(asset)}, {"registry_domain", std::to_string(domain_)}}));
    return Result<const Entry*>::Success(&entries_[asset.index]);
}

Result<AssetId> AssetRegistry::Register(AssetDesc description) {
    if (domain_ == 0 || entries_.size() >= AssetId::invalid_index)
        return Result<AssetId>::Failure(Error(ErrorCode::OutOfMemory, "Asset identity space exhausted"));
    if (description.name.empty())
        return Result<AssetId>::Failure(Error(ErrorCode::InvalidArgument, "Asset name cannot be empty"));
    for (const auto& entry : entries_)
        if (entry.description.name == description.name)
            return Result<AssetId>::Failure(Error(ErrorCode::InvalidArgument, "Asset name is already registered",
                {{"name", description.name}}));
    const AssetId id{domain_, static_cast<std::uint32_t>(entries_.size()), 1};
    entries_.push_back(Entry{std::move(description)});
    return Result<AssetId>::Success(id);
}

Result<void> AssetRegistry::AddDependency(AssetId asset, AssetId dependency) {
    auto target = Resolve(asset);
    if (!target) return Result<void>::Failure(std::move(target).GetError());
    if (!Contains(dependency))
        return Result<void>::Failure(Error(ErrorCode::NotFound, "Dependency asset is missing or foreign",
            {{"asset", Label(asset)}, {"dependency", Label(dependency)}}));
    if (target.Value()->state != AssetState::Registered)
        return InvalidState("Dependencies can only change before loading", asset);
    if (std::find(target.Value()->dependencies.begin(), target.Value()->dependencies.end(), dependency) !=
        target.Value()->dependencies.end())
        return Result<void>::Success();
    target.Value()->dependencies.push_back(dependency);
    auto validation = ValidateDependencies(asset);
    if (validation) return validation;
    target.Value()->dependencies.pop_back();
    return validation;
}

Result<void> AssetRegistry::ValidateDependencies(AssetId asset) const {
    std::vector<unsigned char> visited(entries_.size());
    std::vector<unsigned char> active(entries_.size());
    std::function<Result<void>(AssetId)> visit = [&](AssetId current) -> Result<void> {
        if (!Contains(current))
            return Result<void>::Failure(Error(ErrorCode::NotFound, "Asset graph contains a missing dependency",
                {{"asset", Label(current)}}));
        if (active[current.index])
            return Result<void>::Failure(Error(ErrorCode::DependencyFailed, "Asset dependency cycle detected",
                {{"asset", Label(asset)}, {"cycle_member", Label(current)}}));
        if (visited[current.index]) return Result<void>::Success();
        visited[current.index] = active[current.index] = 1;
        for (const auto dependency : entries_[current.index].dependencies) {
            auto result = visit(dependency);
            if (!result) return result;
        }
        active[current.index] = 0;
        return Result<void>::Success();
    };
    return visit(asset);
}

Result<void> AssetRegistry::BeginLoad(AssetId asset) {
    auto entry = Resolve(asset);
    if (!entry) return Result<void>::Failure(std::move(entry).GetError());
    if (entry.Value()->state != AssetState::Registered)
        return InvalidState("Asset can only begin loading from Registered", asset);
    auto validation = ValidateDependencies(asset);
    if (!validation) return validation;
    entry.Value()->state = AssetState::Loading;
    entry.Value()->has_error = false;
    entry.Value()->payload.clear();
    return Result<void>::Success();
}

Result<void> AssetRegistry::CompleteLoad(AssetId asset, std::vector<std::byte> payload) {
    auto entry = Resolve(asset);
    if (!entry) return Result<void>::Failure(std::move(entry).GetError());
    if (entry.Value()->state != AssetState::Loading)
        return InvalidState("Asset can only complete from Loading", asset);
    for (const auto dependency : entry.Value()->dependencies) {
        const auto& dependency_entry = entries_[dependency.index];
        if (dependency_entry.state != AssetState::Ready)
            return Result<void>::Failure(Error(ErrorCode::DependencyFailed,
                "Asset cannot become ready before all dependencies are ready",
                {{"asset", Label(asset)}, {"dependency", Label(dependency)}}));
    }
    entry.Value()->payload = std::move(payload);
    entry.Value()->state = AssetState::Ready;
    return Result<void>::Success();
}

Result<void> AssetRegistry::FailLoad(AssetId asset, Error failure) {
    auto entry = Resolve(asset);
    if (!entry) return Result<void>::Failure(std::move(entry).GetError());
    if (entry.Value()->state != AssetState::Loading)
        return InvalidState("Asset can only fail from Loading", asset);
    entry.Value()->payload.clear();
    entry.Value()->error = std::move(failure);
    entry.Value()->has_error = true;
    entry.Value()->state = AssetState::Failed;
    return Result<void>::Success();
}

Result<AssetInfo> AssetRegistry::Inspect(AssetId asset) const {
    auto entry = Resolve(asset);
    if (!entry) return Result<AssetInfo>::Failure(std::move(entry).GetError());
    const auto& source = *entry.Value();
    AssetInfo result{asset, source.description.name, source.description.kind, source.state,
        source.description.source_uri, source.dependencies, source.payload.size(), source.error, source.has_error};
    return Result<AssetInfo>::Success(std::move(result));
}

Result<AssetId> AssetRegistry::Find(std::string_view name) const {
    for (std::size_t index = 0; index < entries_.size(); ++index)
        if (entries_[index].description.name == name)
            return Result<AssetId>::Success({domain_, static_cast<std::uint32_t>(index), 1});
    return Result<AssetId>::Failure(Error(ErrorCode::NotFound, "Asset name is not registered",
        {{"name", std::string(name)}}));
}

Result<std::span<const std::byte>> AssetRegistry::Payload(AssetId asset) const {
    auto entry = Resolve(asset);
    if (!entry) return Result<std::span<const std::byte>>::Failure(std::move(entry).GetError());
    if (entry.Value()->state != AssetState::Ready)
        return Result<std::span<const std::byte>>::Failure(Error(ErrorCode::NotFound,
            "Asset payload is unavailable until Ready", {{"asset", Label(asset)}}));
    return Result<std::span<const std::byte>>::Success(entry.Value()->payload);
}
} // namespace art::asset
