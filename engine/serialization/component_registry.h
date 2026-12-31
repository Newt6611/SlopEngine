#pragma once

#include "engine/components/collision_filter_3d.h"
#include "scene_data.h"

#include <flecs.h>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>
#include <map>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace slop {
using SceneValue =
    std::variant<float, bool, int, glm::vec2, glm::vec3, glm::vec4, std::string, CollisionFilter3D>;
using SceneFields = std::map<std::string, SceneValue, std::less<>>;
using SceneComponents = std::map<std::string, SceneFields, std::less<>>;

struct SceneField {
    std::string Name;
    SceneValue Type;
};

struct SceneComponent {
    std::string Name;
    std::string Path;
    std::vector<SceneField> Fields;

    flecs::entity_t Id(const flecs::world& world) const;
    const SceneField& Field(std::string_view name) const;
    SceneFields Read(flecs::entity entity) const;
    void Write(flecs::entity entity, const SceneFields& fields) const;
};

// A snapshot of names and field types, independent of world-local IDs and offsets.
using SceneRegistry = std::vector<SceneComponent>;
void RegisterPhysics3DComponents(flecs::world& world);
void RegisterSceneComponents(flecs::world& world);
SceneRegistry ReflectSceneComponents(flecs::world& world);
const SceneRegistry& ComponentRegistry();
const SceneComponent& FindSceneComponent(std::string_view name, const SceneRegistry& types);
void ApplySceneComponents(flecs::entity entity, const SceneComponents& components,
                          const SceneRegistry& types = ComponentRegistry());
SceneComponents CaptureSceneComponents(flecs::entity entity,
                                       const SceneRegistry& types = ComponentRegistry());
} // namespace slop
