#pragma once

#include <art/asset-core/AssetRegistry.hpp>
#include <art/core/Handle.hpp>
#include <art/core/Result.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace art::scene {
struct EntityTag {};
using EntityId = Handle<EntityTag>;

struct Vec3 {
    float x = 0.0F;
    float y = 0.0F;
    float z = 0.0F;
    friend bool operator==(const Vec3&, const Vec3&) = default;
};

struct Quaternion {
    float x = 0.0F;
    float y = 0.0F;
    float z = 0.0F;
    float w = 1.0F;
    friend bool operator==(const Quaternion&, const Quaternion&) = default;
};

struct Transform {
    Vec3 translation{};
    Quaternion rotation{};
    Vec3 scale{1.0F, 1.0F, 1.0F};
    friend bool operator==(const Transform&, const Transform&) = default;
};

// Column-major affine matrix. World transforms are derived on demand and do
// not grant callers a mutable view of scene state.
struct Matrix4 {
    float values[16]{};
    friend bool operator==(const Matrix4&, const Matrix4&) = default;
};

enum class Projection { Perspective, Orthographic };
struct Camera {
    Projection projection = Projection::Perspective;
    float vertical_fov_radians = 1.0471975512F;
    float near_clip = 0.1F;
    float far_clip = 1000.0F;
    friend bool operator==(const Camera&, const Camera&) = default;
};

enum class LightKind { Directional, Point, Spot };
struct Light {
    LightKind kind = LightKind::Point;
    Vec3 color{1.0F, 1.0F, 1.0F};
    float intensity = 1.0F;
    float range = 0.0F;
    friend bool operator==(const Light&, const Light&) = default;
};

struct MeshReference {
    asset::AssetId mesh;
    std::optional<asset::AssetId> material;
    friend bool operator==(const MeshReference&, const MeshReference&) = default;
};

struct EntityInfo {
    EntityId id;
    std::string name;
    std::optional<EntityId> parent;
    std::vector<EntityId> children;
    Transform local_transform;
    Matrix4 world_transform;
    std::optional<Camera> camera;
    std::optional<Light> light;
    std::optional<MeshReference> mesh;
};

enum class SceneChangeKind { Created, Destroyed, Hierarchy, Transform, Camera, Light, Mesh };
struct SceneChange {
    std::uint64_t revision = 0;
    EntityId entity;
    SceneChangeKind kind = SceneChangeKind::Created;
};

// Authoritative, CPU-only scene storage. All calls are externally
// synchronized. Entity handles borrow identity from this scene; snapshots and
// change records are values that remain readable after subsequent mutations.
class Scene {
public:
    Scene() noexcept;
    Scene(const Scene&) = delete;
    Scene& operator=(const Scene&) = delete;
    Scene(Scene&&) = delete;
    Scene& operator=(Scene&&) = delete;
    ~Scene();

    [[nodiscard]] Result<EntityId> CreateEntity(std::string name = {});
    [[nodiscard]] Result<void> DestroyEntity(EntityId entity);
    [[nodiscard]] Result<void> SetParent(EntityId child, std::optional<EntityId> parent);
    [[nodiscard]] Result<void> SetLocalTransform(EntityId entity, Transform transform);
    [[nodiscard]] Result<void> SetCamera(EntityId entity, std::optional<Camera> camera);
    [[nodiscard]] Result<void> SetLight(EntityId entity, std::optional<Light> light);
    [[nodiscard]] Result<void> SetMesh(EntityId entity, std::optional<MeshReference> mesh);
    [[nodiscard]] Result<EntityInfo> Inspect(EntityId entity) const;
    [[nodiscard]] bool Contains(EntityId entity) const noexcept;
    [[nodiscard]] std::size_t Size() const noexcept;
    [[nodiscard]] std::uint64_t Revision() const noexcept;

    // Transfers pending edits since the previous drain. Consumers use this to
    // update derived render data without relying on full-scene traversal.
    [[nodiscard]] std::vector<SceneChange> DrainChanges();

private:
    struct Entity;
    [[nodiscard]] Result<Entity*> Resolve(EntityId entity);
    [[nodiscard]] Result<const Entity*> Resolve(EntityId entity) const;
    [[nodiscard]] Result<void> DestroySubtree(EntityId entity);
    [[nodiscard]] Result<Matrix4> WorldTransform(EntityId entity) const;
    void Record(EntityId entity, SceneChangeKind kind);
    class Storage;
    Storage* storage_ = nullptr;
};
} // namespace art::scene
