#include <art/asset-core/AssetRegistry.hpp>
#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstddef>
#include <vector>

using namespace art;
using namespace art::asset;

namespace {
AssetId Register(AssetRegistry& registry, const char* name) {
    auto result = registry.Register({name, AssetKind::Binary, "memory://fixture"});
    REQUIRE(result);
    return result.Value();
}
std::vector<std::byte> Bytes(std::initializer_list<unsigned char> values) {
    std::vector<std::byte> result;
    for (const auto value : values) result.push_back(static_cast<std::byte>(value));
    return result;
}
}

TEST_CASE("Asset registry inspects CPU payloads without RHI", "[asset]") {
    AssetRegistry registry;
    auto mesh = registry.Register({"cube", AssetKind::Mesh, "assets/cube.mesh"});
    REQUIRE(mesh);
    REQUIRE(registry.BeginLoad(mesh.Value()));
    REQUIRE(registry.CompleteLoad(mesh.Value(), Bytes({1, 2, 3, 4})));

    auto info = registry.Inspect(mesh.Value());
    REQUIRE(info);
    REQUIRE(info.Value().name == "cube");
    REQUIRE(info.Value().kind == AssetKind::Mesh);
    REQUIRE(info.Value().state == AssetState::Ready);
    REQUIRE(info.Value().payload_size == 4);
    REQUIRE(registry.Find("cube").Value() == mesh.Value());
    REQUIRE(registry.Payload(mesh.Value()).Value().size() == 4);
    REQUIRE(registry.Size() == 1);
}

TEST_CASE("Asset dependencies gate readiness and preserve structured failures", "[asset]") {
    AssetRegistry registry;
    auto texture = Register(registry, "texture");
    auto material = Register(registry, "material");
    REQUIRE(registry.AddDependency(material, texture));
    REQUIRE(registry.BeginLoad(material));
    auto pending = registry.CompleteLoad(material, Bytes({1}));
    REQUIRE_FALSE(pending);
    REQUIRE(pending.GetError().code == ErrorCode::DependencyFailed);
    REQUIRE(pending.GetError().context[0].key == "asset");
    REQUIRE(registry.BeginLoad(texture));
    REQUIRE(registry.CompleteLoad(texture, Bytes({2})));
    REQUIRE(registry.CompleteLoad(material, Bytes({3, 4})));
    REQUIRE(registry.Inspect(material).Value().state == AssetState::Ready);

    auto failed = Register(registry, "failed");
    REQUIRE(registry.BeginLoad(failed));
    REQUIRE(registry.FailLoad(failed, Error(ErrorCode::ImportFailed, "bad fixture",
        {{"line", "7"}})));
    auto info = registry.Inspect(failed);
    REQUIRE(info.Value().state == AssetState::Failed);
    REQUIRE(info.Value().has_error);
    REQUIRE(info.Value().last_error.code == ErrorCode::ImportFailed);
    REQUIRE(info.Value().last_error.context[0].value == "7");
    REQUIRE_FALSE(registry.Payload(failed));
}

TEST_CASE("Asset registry rejects missing foreign duplicate and cyclic dependencies", "[asset]") {
    AssetRegistry registry;
    AssetRegistry foreign_registry;
    auto a = Register(registry, "a");
    auto b = Register(registry, "b");
    auto foreign = Register(foreign_registry, "foreign");
    REQUIRE_FALSE(registry.AddDependency(a, foreign));
    REQUIRE(registry.AddDependency(a, b));
    auto cycle = registry.AddDependency(b, a);
    REQUIRE_FALSE(cycle);
    REQUIRE(cycle.GetError().code == ErrorCode::DependencyFailed);
    REQUIRE(cycle.GetError().context[0].key == "asset");
    REQUIRE(registry.Inspect(b).Value().dependencies.empty());
    REQUIRE_FALSE(registry.Register({"a"}));
    REQUIRE_FALSE(registry.Register({}));
    REQUIRE_FALSE(registry.Find("absent"));
    REQUIRE_FALSE(registry.Inspect({}));
}

TEST_CASE("Asset loading state transitions are explicit", "[asset]") {
    AssetRegistry registry;
    auto asset = Register(registry, "state");
    REQUIRE_FALSE(registry.CompleteLoad(asset, {}));
    REQUIRE_FALSE(registry.FailLoad(asset, Error(ErrorCode::ImportFailed)));
    REQUIRE(registry.BeginLoad(asset));
    REQUIRE_FALSE(registry.BeginLoad(asset));
    REQUIRE(registry.FailLoad(asset, Error(ErrorCode::ImportFailed)));
    REQUIRE_FALSE(registry.BeginLoad(asset));
    REQUIRE_FALSE(registry.AddDependency(asset, asset));
}
