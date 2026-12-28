#include "component_registry.h"

#include "engine/components/button.h"
#include "engine/components/control.h"
#include "engine/components/draggable.h"
#include "engine/components/fly_camera_controller.h"
#include "engine/components/light.h"
#include "engine/components/ui_image.h"

#include <algorithm>
#include <stdexcept>

namespace slop {
namespace {
template <class T> struct Component : SceneComponent {
    explicit Component(const char* name)
        : SceneComponent{name,
                         [](const flecs::world& world) -> flecs::entity_t { return world.id<T>(); },
                         {}} {}

    template <class V> Component& Member(const char* name, V T::* member) {
        Fields.push_back({name, T{}.*member,
                          [=](flecs::world& world) { world.component<T>().member(member, name); }});
        return *this;
    }
};

const ecs_member_t& Meta(flecs::world_t* world, flecs::entity_t type, const SceneField& field) {
    auto* member = ecs_struct_get_member(world, type, field.Name.c_str());
    if (!member)
        throw std::logic_error("Unregistered scene field: " + field.Name);
    return *member;
}
} // namespace

const std::vector<SceneComponent>& ComponentRegistry() {
    static const std::vector<SceneComponent> registry{
        Component<PointLight>("PointLight")
            .Member("Position", &PointLight::Position)
            .Member("Color", &PointLight::Color)
            .Member("Intensity", &PointLight::Intensity),
        Component<DirectionalLight>("DirectionalLight")
            .Member("SurfaceToLight", &DirectionalLight::SurfaceToLight)
            .Member("Color", &DirectionalLight::Color)
            .Member("Intensity", &DirectionalLight::Intensity),
        Component<SpotLight>("SpotLight")
            .Member("Position", &SpotLight::Position)
            .Member("Forward", &SpotLight::Forward)
            .Member("Color", &SpotLight::Color)
            .Member("Intensity", &SpotLight::Intensity)
            .Member("InnerCutoffDegrees", &SpotLight::InnerCutoffDegrees)
            .Member("OuterCutoffDegrees", &SpotLight::OuterCutoffDegrees),
        Component<FlyCameraController>("FlyCameraController")
            .Member("Speed", &FlyCameraController::Speed)
            .Member("Sensitivity", &FlyCameraController::Sensitivity)
            .Member("EnableLightPreview", &FlyCameraController::EnableLightPreview),
        Component<Control>("Control")
            .Member("AnchorMin", &Control::AnchorMin)
            .Member("AnchorMax", &Control::AnchorMax)
            .Member("OffsetMin", &Control::OffsetMin)
            .Member("OffsetMax", &Control::OffsetMax),
        Component<Button>("Button").Member("Disabled", &Button::Disabled),
        Component<Draggable>("Draggable").Member("Threshold", &Draggable::Threshold),
        Component<UIImage>("UIImage").Member("Color", &UIImage::Color),
    };
    return registry;
}

const SceneComponent& FindSceneComponent(std::string_view name) {
    const auto& types = ComponentRegistry();
    auto it = std::ranges::find(types, name, &SceneComponent::Name);
    if (it == types.end())
        throw std::runtime_error("Unsupported scene component: " + std::string(name));
    return *it;
}

const SceneField& SceneComponent::Field(std::string_view name) const {
    auto it = std::ranges::find(Fields, name, &SceneField::Name);
    if (it == Fields.end())
        throw std::runtime_error("Unsupported field: " + Name + "." + std::string(name));
    return *it;
}

void RegisterSceneComponents(flecs::world& world) {
    for (const auto& type : ComponentRegistry()) {
        const auto id = type.Id(world);
        for (const auto& field : type.Fields) {
            if (!ecs_struct_get_member(world, id, field.Name.c_str()))
                field.Register(world);
            const auto& member = Meta(world, id, field);
            std::visit(
                [&](auto value) {
                    if (member.type != world.id<decltype(value)>() || member.count > 1)
                        throw std::logic_error("Incompatible Flecs member: " + type.Name + "." +
                                               field.Name);
                },
                field.Default);
        }
    }
}

SceneFields SceneComponent::Read(flecs::entity entity) const {
    auto world = entity.world();
    auto id = Id(world);
    auto* bytes = static_cast<const std::byte*>(ecs_get_id(world, entity, id));
    if (!bytes)
        throw std::logic_error("Entity lacks " + Name);
    SceneFields fields;
    for (const auto& field : Fields) {
        auto* ptr = bytes + Meta(world, id, field).offset;
        std::visit(
            [&](auto value) {
                fields.emplace(field.Name, *reinterpret_cast<const decltype(value)*>(ptr));
            },
            field.Default);
    }
    return fields;
}

void SceneComponent::Write(flecs::entity entity, const SceneFields& fields) const {
    auto world = entity.world();
    auto id = Id(world);
    if (!ecs_owns_id(world, entity, id))
        entity.add(id);
    auto* bytes = static_cast<std::byte*>(ecs_get_mut_id(world, entity, id));
    for (const auto& [name, value] : fields) {
        const auto& field = Field(name);
        if (field.Default.index() != value.index())
            throw std::runtime_error("Invalid field: " + Name + "." + name);
        auto* ptr = bytes + Meta(world, id, field).offset;
        std::visit([&](auto v) { *reinterpret_cast<decltype(v)*>(ptr) = v; }, value);
    }
    ecs_modified_id(world, entity, id);
}

void ApplySceneComponents(flecs::entity entity, const SceneComponents& components) {
    for (const auto& [name, fields] : components)
        FindSceneComponent(name).Write(entity, fields);
}

SceneComponents CaptureSceneComponents(flecs::entity entity) {
    SceneComponents result;
    for (const auto& type : ComponentRegistry())
        if (ecs_owns_id(entity.world(), entity, type.Id(entity.world())))
            result.emplace(type.Name, type.Read(entity));
    return result;
}
} // namespace slop
