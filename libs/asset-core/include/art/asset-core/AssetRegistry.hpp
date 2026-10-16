#pragma once

#include <art/core/Handle.hpp>
#include <art/core/Result.hpp>

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace art::asset {
struct AssetTag;
using AssetId = Handle<AssetTag>;

enum class AssetKind { Binary, Mesh, Texture, Material, Animation, Scene };
enum class AssetState { Registered, Loading, Ready, Failed };

struct AssetDesc {
    std::string name;
    AssetKind kind = AssetKind::Binary;
    std::string source_uri;
};

struct AssetInfo {
    AssetId id;
    std::string name;
    AssetKind kind = AssetKind::Binary;
    AssetState state = AssetState::Registered;
    std::string source_uri;
    std::vector<AssetId> dependencies;
    std::size_t payload_size = 0;
    Error last_error{ErrorCode::InvalidArgument};
    bool has_error = false;
};

// A CPU-only registry. Externally synchronize all calls and invalidate all
// returned spans/references when this registry mutates or is destroyed.
class AssetRegistry {
public:
    AssetRegistry() noexcept;
    AssetRegistry(const AssetRegistry&) = delete;
    AssetRegistry& operator=(const AssetRegistry&) = delete;
    AssetRegistry(AssetRegistry&&) = delete;
    AssetRegistry& operator=(AssetRegistry&&) = delete;
    ~AssetRegistry();

    [[nodiscard]] Result<AssetId> Register(AssetDesc description);
    [[nodiscard]] Result<void> AddDependency(AssetId asset, AssetId dependency);
    [[nodiscard]] Result<void> BeginLoad(AssetId asset);
    [[nodiscard]] Result<void> CompleteLoad(AssetId asset, std::vector<std::byte> payload);
    [[nodiscard]] Result<void> FailLoad(AssetId asset, Error failure);
    [[nodiscard]] Result<AssetInfo> Inspect(AssetId asset) const;
    [[nodiscard]] Result<AssetId> Find(std::string_view name) const;
    [[nodiscard]] Result<std::span<const std::byte>> Payload(AssetId asset) const;
    [[nodiscard]] bool Contains(AssetId asset) const noexcept;
    [[nodiscard]] std::size_t Size() const noexcept;

private:
    struct Entry;
    [[nodiscard]] Result<Entry*> Resolve(AssetId asset);
    [[nodiscard]] Result<const Entry*> Resolve(AssetId asset) const;
    [[nodiscard]] Result<void> ValidateDependencies(AssetId asset) const;
    std::uint64_t domain_;
    std::vector<Entry> entries_;
};
} // namespace art::asset
