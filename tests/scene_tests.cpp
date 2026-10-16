#include <art/scene-core/Scene.hpp>
#include <catch2/catch_test_macros.hpp>

using namespace art;
using namespace art::scene;

TEST_CASE("Scene owns headless entities and optional view components", "[scene]") {
    Scene scene;
    auto camera = scene.CreateEntity("camera");
    REQUIRE(camera);
    REQUIRE(scene.SetCamera(camera.Value(), Camera{}));
    REQUIRE(scene.SetLight(camera.Value(), Light{LightKind::Directional, {0.5F, 0.6F, 0.7F}, 3.0F}));
    auto info = scene.Inspect(camera.Value());
    REQUIRE(info);
    REQUIRE(info.Value().name == "camera");
    REQUIRE(info.Value().camera.has_value());
    REQUIRE(info.Value().light->kind == LightKind::Directional);
    REQUIRE(scene.Size() == 1);
}

TEST_CASE("Scene propagates parent transforms and rejects hierarchy cycles", "[scene]") {
    Scene scene;
    auto parent = scene.CreateEntity("parent");
    auto child = scene.CreateEntity("child");
    REQUIRE(parent); REQUIRE(child);
    REQUIRE(scene.SetLocalTransform(parent.Value(), Transform{Vec3{2.0F, 3.0F, 4.0F}}));
    REQUIRE(scene.SetLocalTransform(child.Value(), Transform{Vec3{5.0F, 6.0F, 7.0F}}));
    REQUIRE(scene.SetParent(child.Value(), parent.Value()));
    auto info = scene.Inspect(child.Value());
    REQUIRE(info.Value().world_transform.values[12] == 7.0F);
    REQUIRE(info.Value().world_transform.values[13] == 9.0F);
    REQUIRE(info.Value().world_transform.values[14] == 11.0F);
    REQUIRE_FALSE(scene.SetParent(parent.Value(), child.Value()));
    REQUIRE_FALSE(scene.SetParent(parent.Value(), parent.Value()));
}

TEST_CASE("Scene deletes subtrees and stale handles are rejected", "[scene]") {
    Scene scene;
    auto root = scene.CreateEntity("root");
    auto child = scene.CreateEntity("child");
    REQUIRE(scene.SetParent(child.Value(), root.Value()));
    (void)scene.DrainChanges();
    REQUIRE(scene.DestroyEntity(root.Value()));
    REQUIRE(scene.Size() == 0);
    REQUIRE_FALSE(scene.Inspect(root.Value()));
    REQUIRE_FALSE(scene.SetLight(child.Value(), Light{}));
    const auto changes = scene.DrainChanges();
    REQUIRE(changes.size() == 2);
    REQUIRE(changes[0].kind == SceneChangeKind::Destroyed);
    REQUIRE(changes[1].kind == SceneChangeKind::Destroyed);
}

TEST_CASE("Scene change drain identifies edits for derived consumers", "[scene]") {
    Scene scene;
    auto entity = scene.CreateEntity("mesh");
    REQUIRE(entity);
    REQUIRE(scene.SetLocalTransform(entity.Value(), Transform{Vec3{1.0F, 0.0F, 0.0F}}));
    REQUIRE(scene.SetMesh(entity.Value(), MeshReference{}));
    const auto changes = scene.DrainChanges();
    REQUIRE(changes.size() == 3);
    REQUIRE(changes[0].kind == SceneChangeKind::Created);
    REQUIRE(changes[1].kind == SceneChangeKind::Transform);
    REQUIRE(changes[2].kind == SceneChangeKind::Mesh);
    REQUIRE(changes[0].revision < changes[2].revision);
    REQUIRE(scene.DrainChanges().empty());
}
