#include <art/scene-core/Scene.hpp>

#include <art/core/HandlePool.hpp>

#include <algorithm>
#include <cmath>
#include <new>
#include <utility>

namespace art::scene {
struct Scene::Entity {
    std::string name;
    std::optional<EntityId> parent;
    std::vector<EntityId> children;
    Transform transform;
    std::optional<Camera> camera;
    std::optional<Light> light;
    std::optional<MeshReference> mesh;
};

class Scene::Storage {
public:
    HandlePool<EntityTag> identities;
    std::vector<std::optional<Entity>> entities;
    std::uint64_t revision = 0;
    std::vector<SceneChange> changes;
};

namespace {
Matrix4 Identity() {
    Matrix4 value{};
    value.values[0] = value.values[5] = value.values[10] = value.values[15] = 1.0F;
    return value;
}

Matrix4 Multiply(const Matrix4& left, const Matrix4& right) {
    Matrix4 result{};
    for (int column = 0; column < 4; ++column)
        for (int row = 0; row < 4; ++row)
            for (int index = 0; index < 4; ++index)
                result.values[column * 4 + row] += left.values[index * 4 + row] * right.values[column * 4 + index];
    return result;
}

Matrix4 LocalMatrix(const Transform& transform) {
    const auto& q = transform.rotation;
    const float xx = q.x * q.x, yy = q.y * q.y, zz = q.z * q.z;
    const float xy = q.x * q.y, xz = q.x * q.z, yz = q.y * q.z;
    const float wx = q.w * q.x, wy = q.w * q.y, wz = q.w * q.z;
    Matrix4 result = Identity();
    result.values[0] = (1.0F - 2.0F * (yy + zz)) * transform.scale.x;
    result.values[1] = (2.0F * (xy + wz)) * transform.scale.x;
    result.values[2] = (2.0F * (xz - wy)) * transform.scale.x;
    result.values[4] = (2.0F * (xy - wz)) * transform.scale.y;
    result.values[5] = (1.0F - 2.0F * (xx + zz)) * transform.scale.y;
    result.values[6] = (2.0F * (yz + wx)) * transform.scale.y;
    result.values[8] = (2.0F * (xz + wy)) * transform.scale.z;
    result.values[9] = (2.0F * (yz - wx)) * transform.scale.z;
    result.values[10] = (1.0F - 2.0F * (xx + yy)) * transform.scale.z;
    result.values[12] = transform.translation.x;
    result.values[13] = transform.translation.y;
    result.values[14] = transform.translation.z;
    return result;
}

Error Missing(EntityId entity) {
    return Error(ErrorCode::NotFound, "Entity is missing, stale or belongs to another scene",
        {{"entity", std::to_string(entity.domain) + ":" + std::to_string(entity.index)}});
}
}

Scene::Scene() noexcept : storage_(new Storage()) {}
Scene::~Scene() { delete storage_; }

Result<Scene::Entity*> Scene::Resolve(EntityId entity) {
    if (!storage_->identities.Contains(entity) || entity.index >= storage_->entities.size() ||
        !storage_->entities[entity.index])
        return Result<Entity*>::Failure(Missing(entity));
    return Result<Entity*>::Success(&*storage_->entities[entity.index]);
}
Result<const Scene::Entity*> Scene::Resolve(EntityId entity) const {
    if (!storage_->identities.Contains(entity) || entity.index >= storage_->entities.size() ||
        !storage_->entities[entity.index])
        return Result<const Entity*>::Failure(Missing(entity));
    return Result<const Entity*>::Success(&*storage_->entities[entity.index]);
}
bool Scene::Contains(EntityId entity) const noexcept { return storage_->identities.Contains(entity); }
std::size_t Scene::Size() const noexcept { return storage_->identities.Size(); }
std::uint64_t Scene::Revision() const noexcept { return storage_->revision; }
void Scene::Record(EntityId entity, SceneChangeKind kind) {
    storage_->changes.push_back({++storage_->revision, entity, kind});
}

Result<EntityId> Scene::CreateEntity(std::string name) {
    auto result = storage_->identities.Emplace();
    if (!result) return Result<EntityId>::Failure(std::move(result).GetError());
    try {
        if (storage_->entities.size() <= result.Value().index)
            storage_->entities.resize(static_cast<std::size_t>(result.Value().index) + 1);
        storage_->entities[result.Value().index].emplace(Entity{std::move(name)});
    } catch (const std::bad_alloc&) {
        (void)storage_->identities.Erase(result.Value());
        return Result<EntityId>::Failure(Error(ErrorCode::OutOfMemory, "Scene entity allocation failed"));
    }
    Record(result.Value(), SceneChangeKind::Created);
    return result;
}

Result<void> Scene::SetParent(EntityId child, std::optional<EntityId> parent) {
    auto child_entity = Resolve(child);
    if (!child_entity) return Result<void>::Failure(std::move(child_entity).GetError());
    if (parent && !Contains(*parent)) return Result<void>::Failure(Missing(*parent));
    if (parent && *parent == child)
        return Result<void>::Failure(Error(ErrorCode::InvalidArgument, "An entity cannot parent itself"));
    for (auto current = parent; current; ) {
        if (*current == child)
            return Result<void>::Failure(Error(ErrorCode::InvalidArgument, "Hierarchy cycle detected"));
        current = Resolve(*current).Value()->parent;
    }
    if (child_entity.Value()->parent == parent) return Result<void>::Success();
    if (child_entity.Value()->parent) {
        auto old_parent = Resolve(*child_entity.Value()->parent).Value();
        std::erase(old_parent->children, child);
    }
    child_entity.Value()->parent = parent;
    if (parent) Resolve(*parent).Value()->children.push_back(child);
    Record(child, SceneChangeKind::Hierarchy);
    return Result<void>::Success();
}

Result<void> Scene::SetLocalTransform(EntityId entity, Transform transform) {
    auto found = Resolve(entity);
    if (!found) return Result<void>::Failure(std::move(found).GetError());
    found.Value()->transform = transform;
    Record(entity, SceneChangeKind::Transform);
    return Result<void>::Success();
}
Result<void> Scene::SetCamera(EntityId entity, std::optional<Camera> camera) {
    auto found = Resolve(entity);
    if (!found) return Result<void>::Failure(std::move(found).GetError());
    found.Value()->camera = std::move(camera); Record(entity, SceneChangeKind::Camera);
    return Result<void>::Success();
}
Result<void> Scene::SetLight(EntityId entity, std::optional<Light> light) {
    auto found = Resolve(entity);
    if (!found) return Result<void>::Failure(std::move(found).GetError());
    found.Value()->light = std::move(light); Record(entity, SceneChangeKind::Light);
    return Result<void>::Success();
}
Result<void> Scene::SetMesh(EntityId entity, std::optional<MeshReference> mesh) {
    auto found = Resolve(entity);
    if (!found) return Result<void>::Failure(std::move(found).GetError());
    found.Value()->mesh = std::move(mesh); Record(entity, SceneChangeKind::Mesh);
    return Result<void>::Success();
}

Result<Matrix4> Scene::WorldTransform(EntityId entity) const {
    auto found = Resolve(entity);
    if (!found) return Result<Matrix4>::Failure(std::move(found).GetError());
    const auto local = LocalMatrix(found.Value()->transform);
    if (!found.Value()->parent) return Result<Matrix4>::Success(local);
    auto parent = WorldTransform(*found.Value()->parent);
    if (!parent) return parent;
    return Result<Matrix4>::Success(Multiply(parent.Value(), local));
}
Result<EntityInfo> Scene::Inspect(EntityId entity) const {
    auto found = Resolve(entity);
    if (!found) return Result<EntityInfo>::Failure(std::move(found).GetError());
    auto world = WorldTransform(entity);
    if (!world) return Result<EntityInfo>::Failure(std::move(world).GetError());
    const auto& source = *found.Value();
    return Result<EntityInfo>::Success({entity, source.name, source.parent, source.children,
        source.transform, world.Value(), source.camera, source.light, source.mesh});
}

Result<void> Scene::DestroySubtree(EntityId entity) {
    auto found = Resolve(entity);
    if (!found) return Result<void>::Failure(std::move(found).GetError());
    const auto children = found.Value()->children;
    for (const auto child : children) {
        auto removed = DestroySubtree(child);
        if (!removed) return removed;
    }
    if (found.Value()->parent) {
        auto parent = Resolve(*found.Value()->parent).Value();
        std::erase(parent->children, entity);
    }
    storage_->entities[entity.index].reset();
    auto erased = storage_->identities.Erase(entity);
    if (!erased) return erased;
    Record(entity, SceneChangeKind::Destroyed);
    return Result<void>::Success();
}
Result<void> Scene::DestroyEntity(EntityId entity) { return DestroySubtree(entity); }
std::vector<SceneChange> Scene::DrainChanges() { return std::exchange(storage_->changes, {}); }
} // namespace art::scene
