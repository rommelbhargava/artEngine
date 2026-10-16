#include <art/engine-command/CommandProcessor.hpp>
#include <catch2/catch_test_macros.hpp>

using namespace art;
using namespace art::command;

TEST_CASE("Command processor executes and undoes entity camera feature and capture commands", "[command]") {
    asset::AssetRegistry assets;
    scene::Scene scene;
    CommandProcessor commands(assets, scene);

    auto entity = commands.Execute({1, CreateEntityCommand{"camera", {}, scene::Transform{scene::Vec3{1.0F, 2.0F, 3.0F}}}});
    REQUIRE(entity);
    REQUIRE(scene.Size() == 1);
    const auto camera_entity = entity.Value().created_entities.front();
    REQUIRE(commands.Execute({2, SetCameraCommand{camera_entity, {scene::Projection::Perspective, 1.0F, 0.1F, 100.0F}}}));
    REQUIRE(commands.Execute({3, SetFeatureCommand{"ambient-occlusion", true}}));
    REQUIRE(commands.Execute({4, CaptureCommand{"golden-frame"}}));
    auto enabled = commands.FeatureEnabled("ambient-occlusion");
    REQUIRE(enabled);
    REQUIRE(enabled.Value());
    REQUIRE(commands.Captures().size() == 1);
    REQUIRE(commands.UndoLast());
    REQUIRE(commands.Captures().empty());
    REQUIRE(commands.UndoLast());
    auto disabled = commands.FeatureEnabled("ambient-occlusion");
    REQUIRE_FALSE(disabled);
    REQUIRE(commands.UndoLast());
    auto camera = scene.Inspect(camera_entity);
    REQUIRE(camera);
    REQUIRE_FALSE(camera.Value().camera.has_value());
}

TEST_CASE("Command validation prevents partial mutations and transactions prevalidate", "[command]") {
    asset::AssetRegistry assets;
    scene::Scene scene;
    CommandProcessor commands(assets, scene);
    REQUIRE_FALSE(commands.Execute({0, CreateEntityCommand{"valid"}}));
    REQUIRE_FALSE(commands.Execute({1, CreateMaterialGridCommand{"", 5, 5, 2.0F}}));
    REQUIRE(scene.Size() == 0);
    const Command transaction[] = {
        {2, CreateEntityCommand{"first"}},
        {3, CreateMaterialGridCommand{"bad", 0, 1, 1.0F}},
    };
    REQUIRE_FALSE(commands.ExecuteTransaction(transaction));
    REQUIRE(scene.Size() == 0);
    REQUIRE(commands.UndoDepth() == 0);
}

TEST_CASE("Command processor creates material grids and replays import intent", "[command]") {
    asset::AssetRegistry assets;
    scene::Scene scene;
    CommandProcessor commands(assets, scene);
    auto grid = commands.Execute({1, CreateMaterialGridCommand{"sphere", 2, 3, 1.5F}});
    REQUIRE(grid);
    REQUIRE(grid.Value().created_entities.size() == 6);
    REQUIRE(scene.Size() == 6);
    REQUIRE(commands.UndoLast());
    REQUIRE(scene.Size() == 0);
    const Command import{2, ImportCommand{"assets/demo.gltf"}};
    REQUIRE(commands.Execute(import));
    REQUIRE(commands.PendingImports().size() == 1);
    REQUIRE(commands.Replay(import));
    REQUIRE(commands.PendingImports().size() == 2);
}
