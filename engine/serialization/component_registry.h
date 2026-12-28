#pragma once

#include <flecs.h>
#include <functional>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>
#include <map>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace slop {
using SceneValue = std::variant<float, bool, glm::vec2, glm::vec3, glm::vec4>;
using SceneFields = std::map<std::string, SceneValue, std::less<>>;
using SceneComponents = std::map<std::string, SceneFields, std::less<>>;

struct SceneField {
    std::string Name;
    SceneValue Default;
    std::function<void(flecs::world&)> Register;
};

struct SceneComponent {
    std::string Name;
    flecs::entity_t (*Id)(const flecs::world&);
    std::vector<SceneField> Fields;

    const SceneField& Field(std::string_view name) const;
    SceneFields Read(flecs::entity entity) const;
    void Write(flecs::entity entity, const SceneFields& fields) const;
};

const std::vector<SceneComponent>& ComponentRegistry();
const SceneComponent& FindSceneComponent(std::string_view name);
// Register after CoreModule has reflected the GLM types, before applying scene data.
void RegisterSceneComponents(flecs::world& world);
void ApplySceneComponents(flecs::entity entity, const SceneComponents& components);
SceneComponents CaptureSceneComponents(flecs::entity entity);
} // namespace slop
