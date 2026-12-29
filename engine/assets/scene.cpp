#include "scene.h"

#include "engine/ecs/hierarchy.h"
#include "engine/modules/modules.h"

#include <stdexcept>
#include <unordered_map>

namespace slop {
bool IsSceneVisible(flecs::entity entity) {
    for (auto current = entity; current; current = current.parent()) {
        if (auto* node = current.try_get<SceneIdentity>(); node && !node->Visible)
            return false;
    }
    return true;
}

flecs::entity SceneInstance::Find(std::string_view id) const {
    for (auto entity : Entities) {
        if (!entity.is_alive())
            continue;
        if (auto* identity = entity.try_get<SceneIdentity>(); identity && identity->Id == id)
            return entity;
    }
    return {};
}

SceneInstance SceneDefinition::Instantiate(
    flecs::world& world, const std::map<std::string, PrefabOverrides>& overrides) const {
    world.import<TransformModule>();
    RegisterSceneComponents(world);
    std::map<std::string, flecs::entity> prefabs;
    for (auto prefab : RegisteredPrefabs(world)) {
        const auto* name = prefab.get<PrefabSource>().Name;
        if (!prefabs.emplace(name, prefab).second)
            throw std::runtime_error("Duplicate prefab: " + std::string(name));
    }
    if (!prefabs.empty())
        RegisterPrefabComponents(world);
    const auto types = ReflectSceneComponents(world);
    std::unordered_map<std::string, flecs::entity> ids;
    SceneInstance result;
    result.Entities.reserve(Entities.size());
    try {
        for (const auto& node : Entities) {
            if (node.Id.empty() || ids.contains(node.Id))
                throw std::runtime_error("Missing or duplicate scene ID: " + node.Id);
            flecs::entity entity;
            if (node.Prefab) {
                const auto& name = node.Prefab->Name;
                auto prefab = prefabs.find(name);
                if (prefab == prefabs.end())
                    throw std::runtime_error("Unregistered scene prefab: " + name);
                auto changes = overrides.find(name);
                auto nodes = InstantiatePrefab(prefab->second, *node.Prefab, types,
                    changes == overrides.end() ? nullptr : &changes->second);
                entity = nodes.front().Entity;
                result.Entities.push_back(entity);
                result.Prefabs.emplace(entity.id(), std::move(nodes));
            } else {
                entity = world.entity();
                result.Entities.push_back(entity);
            }
            ids.emplace(node.Id, entity);
            entity.set<SceneIdentity>({node.Id, node.Name, node.Visible}).set<Transform>(node.Local);
            if (node.Emitter)
                entity.set<ParticleEmitter2D>(*node.Emitter);
            if (node.Sprite)
                entity.set<Sprite2D>(*node.Sprite);
            if (node.Camera)
                entity.set<Camera2D>(*node.Camera);
            ApplySceneComponents(entity, node.Components, types);
        }
        // Parents can appear after their children in the file.
        for (const auto& node : Entities) {
            if (node.Parent.empty())
                continue;
            auto parent = ids.find(node.Parent);
            if (parent == ids.end() || !SetParent(ids.at(node.Id), parent->second))
                throw std::runtime_error("Invalid parent for scene entity: " + node.Id);
        }
    } catch (...) {
        // Deleting a parent also destroys its Flecs children.
        for (auto entity : result.Entities)
            if (entity.is_alive())
                entity.destruct();
        throw;
    }
    return result;
}
} // namespace slop
