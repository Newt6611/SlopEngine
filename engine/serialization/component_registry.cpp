#include "engine/components/scene_3d.h"
#include "engine/components/physics_material_3d.h"
#include "engine/components/rigid_body_3d.h"
#include "engine/components/sphere_collider_3d.h"
#include "engine/components/box_collider_3d.h"
#include "engine/components/capsule_collider_3d.h"
#include "component_registry.h"

#include "engine/components/button_motion.h"
#include "engine/components/button_style.h"
#include "engine/components/control.h"
#include "engine/components/dropdown.h"
#include "engine/components/slider.h"
#include "engine/components/draggable.h"
#include "engine/components/fly_camera_controller.h"
#include "engine/components/light.h"
#include "engine/components/scene_2d.h"
#include "engine/components/stack_layout.h"
#include "engine/components/ui_image.h"

#include "engine/modules/modules.h"

#include <algorithm>
#include <stdexcept>

namespace slop {
namespace {
SceneValue FieldType(const flecs::world& view, const ecs_member_t& member) {
    if (member.count <= 1) {
        if (member.type == view.id<std::string>() || member.type == view.id<LayoutDirection>() ||
            member.type == view.id<BodyType>())
            return std::string{};
        if (member.type == view.id<CollisionFilter3D>())
            return CollisionFilter3D{};
        if (member.type == view.id<float>())
            return 0.f;
        if (member.type == view.id<int>())
            return 0;
        if (member.type == view.id<bool>())
            return false;
        if (member.type == view.id<glm::vec2>())
            return glm::vec2(0);
        if (member.type == view.id<glm::vec3>())
            return glm::vec3(0);
        if (member.type == view.id<glm::vec4>())
            return glm::vec4(0);
    }
    throw std::runtime_error(std::string("Unsupported scene field type: ") + member.name);
}

const ecs_member_t& Meta(const flecs::world& world, flecs::entity_t type, const SceneField& field) {
    auto* member = ecs_struct_get_member(world, type, field.Name.c_str());
    if (!member || FieldType(world, *member).index() != field.Type.index())
        throw std::runtime_error("Incompatible scene field: " + field.Name);
    return *member;
}
} // namespace

void RegisterPhysics3DComponents(flecs::world& ecs) {
    if (ecs.component<RigidBody3D>().has<SceneData>())
        return;
    ecs.component<RigidBody3D>()
        .member(&RigidBody3D::Type, "Type")
        .member(&RigidBody3D::Mass, "Mass")
        .member(&RigidBody3D::GravityScale, "GravityScale")
        .member(&RigidBody3D::LinearDamping, "LinearDamping")
        .member(&RigidBody3D::AngularDamping, "AngularDamping")
        .member(&RigidBody3D::Continuous, "Continuous")
        .add<SceneData>();
    ecs.component<PhysicsMaterial3D>()
        .member(&PhysicsMaterial3D::Friction, "Friction")
        .member(&PhysicsMaterial3D::Restitution, "Restitution")
        .add<SceneData>();
    ecs.component<CollisionFilter3D>()
        .member(&CollisionFilter3D::Category, "Category")
        .member(&CollisionFilter3D::Mask, "Mask");
    ecs.component<CapsuleCollider3D>()
        .member(&CapsuleCollider3D::Radius, "Radius")
        .member(&CapsuleCollider3D::CylinderHeight, "CylinderHeight")
        .member(&CapsuleCollider3D::Offset, "Offset")
        .member(&CapsuleCollider3D::IsTrigger, "IsTrigger")
        .member(&CapsuleCollider3D::Filter, "Filter")
        .add<SceneData>();
    ecs.component<SphereCollider3D>()
        .member(&SphereCollider3D::Radius, "Radius")
        .member(&SphereCollider3D::Offset, "Offset")
        .member(&SphereCollider3D::IsTrigger, "IsTrigger")
        .member(&SphereCollider3D::Filter, "Filter")
        .add<SceneData>();
    ecs.component<BoxCollider3D>()
        .member(&BoxCollider3D::Size, "Size")
        .member(&BoxCollider3D::Offset, "Offset")
        .member(&BoxCollider3D::IsTrigger, "IsTrigger")
        .member(&BoxCollider3D::Filter, "Filter")
        .add<SceneData>();
}

void RegisterSceneComponents(flecs::world& world) {
    struct BuiltinsRegistered {};
    if (world.has<BuiltinsRegistered>())
        return;
    RegisterPhysics3DComponents(world);
    world.component<Model3D>().member(&Model3D::Path, "Path").add<SceneData>();
    world.component<Camera3D>()
        .member(&Camera3D::VerticalFov, "VerticalFov")
        .member(&Camera3D::MinHorizontalFov, "MinHorizontalFov")
        .member(&Camera3D::Near, "Near")
        .member(&Camera3D::Far, "Far")
        .add<SceneData>();
    world.component<Rectangle2D>()
        .member(&Rectangle2D::Size, "Size")
        .member(&Rectangle2D::Color, "Color")
        .member(&Rectangle2D::CornerRadius, "CornerRadius")
        .member(&Rectangle2D::BorderWidth, "BorderWidth")
        .member(&Rectangle2D::BorderColor, "BorderColor")
        .add<SceneData>();
    world.component<Circle2D>()
        .member(&Circle2D::Radius, "Radius")
        .member(&Circle2D::Thickness, "Thickness")
        .member(&Circle2D::Color, "Color")
        .add<SceneData>();
    world.component<Line2D>()
        .member(&Line2D::From, "From")
        .member(&Line2D::To, "To")
        .member(&Line2D::Thickness, "Thickness")
        .member(&Line2D::Color, "Color")
        .add<SceneData>();
    world.component<Text2D>()
        .member(&Text2D::Text, "Text")
        .member(&Text2D::Key, "Key")
        .member(&Text2D::FontPath, "FontPath")
        .member(&Text2D::Size, "Size")
        .member(&Text2D::Offset, "Offset")
        .member(&Text2D::Color, "Color")
        .member(&Text2D::Centered, "Centered")
        .member(&Text2D::WrapWidth, "WrapWidth")
        .add<SceneData>();
    world.component<PointLight>()
        .member(&PointLight::Position, "Position")
        .member(&PointLight::Color, "Color")
        .member(&PointLight::Intensity, "Intensity")
        .add<SceneData>();
    world.component<DirectionalLight>()
        .member(&DirectionalLight::SurfaceToLight, "SurfaceToLight")
        .member(&DirectionalLight::Color, "Color")
        .member(&DirectionalLight::Intensity, "Intensity")
        .add<SceneData>();
    world.component<SpotLight>()
        .member(&SpotLight::Position, "Position")
        .member(&SpotLight::Forward, "Forward")
        .member(&SpotLight::Color, "Color")
        .member(&SpotLight::Intensity, "Intensity")
        .member(&SpotLight::InnerCutoffDegrees, "InnerCutoffDegrees")
        .member(&SpotLight::OuterCutoffDegrees, "OuterCutoffDegrees")
        .add<SceneData>();
    world.component<FlyCameraController>()
        .member(&FlyCameraController::Speed, "Speed")
        .member(&FlyCameraController::Sensitivity, "Sensitivity")
        .member(&FlyCameraController::EnableLightPreview, "EnableLightPreview")
        .add<SceneData>();
    world.component<StackLayout>()
        .member(&StackLayout::Direction, "Direction")
        .member(&StackLayout::Spacing, "Spacing")
        .member(&StackLayout::Padding, "Padding")
        .add<SceneData>();
    world.component<Control>()
        .member(&Control::AnchorMin, "AnchorMin")
        .member(&Control::AnchorMax, "AnchorMax")
        .member(&Control::OffsetMin, "OffsetMin")
        .member(&Control::OffsetMax, "OffsetMax")
        .member(&Control::MarginBefore, "MarginBefore")
        .add<SceneData>();
    world.component<Dropdown>()
        .member(&Dropdown::RowHeight, "RowHeight")
        .member(&Dropdown::Gap, "Gap")
        .member(&Dropdown::Padding, "Padding")
        .member(&Dropdown::OpenAbove, "OpenAbove")
        .member(&Dropdown::Background, "Background")
        .member(&Dropdown::Border, "Border")
        .member(&Dropdown::Highlight, "Highlight")
        .member(&Dropdown::Accent, "Accent")
        .add<SceneData>();
    world.component<Slider>()
        .member(&Slider::Min, "Min")
        .member(&Slider::Max, "Max")
        .member(&Slider::Value, "Value")
        .member(&Slider::Step, "Step")
        .member(&Slider::WheelStep, "WheelStep")
        .member(&Slider::Inset, "Inset")
        .member(&Slider::TrackHeight, "TrackHeight")
        .member(&Slider::ThumbRadius, "ThumbRadius")
        .member(&Slider::BorderWidth, "BorderWidth")
        .member(&Slider::TrackColor, "TrackColor")
        .member(&Slider::FillColor, "FillColor")
        .member(&Slider::BorderColor, "BorderColor")
        .member(&Slider::HoverColor, "HoverColor")
        .member(&Slider::Disabled, "Disabled")
        .add<SceneData>();
    world.component<ButtonMotion>()
        .member(&ButtonMotion::HoverY, "HoverY")
        .member(&ButtonMotion::PressedY, "PressedY")
        .member(&ButtonMotion::Speed, "Speed")
        .member(&ButtonMotion::PressedSpeed, "PressedSpeed")
        .add<SceneData>();
    world.component<ButtonStyle>()
        .member(&ButtonStyle::UseHoverTextColor, "UseHoverTextColor")
        .member(&ButtonStyle::HoverTextColor, "HoverTextColor")
        .member(&ButtonStyle::HoverColor, "HoverColor")
        .member(&ButtonStyle::HoverBorderColor, "HoverBorderColor")
        .member(&ButtonStyle::PressedColor, "PressedColor")
        .member(&ButtonStyle::PressedBorderColor, "PressedBorderColor")
        .member(&ButtonStyle::DisabledColor, "DisabledColor")
        .member(&ButtonStyle::DisabledBorderColor, "DisabledBorderColor")
        .add<SceneData>();
    world.component<Button>().member(&Button::Disabled, "Disabled").add<SceneData>();
    world.component<Draggable>().member(&Draggable::Threshold, "Threshold").add<SceneData>();
    world.component<UIImage>().member(&UIImage::Color, "Color").add<SceneData>();
    world.add<BuiltinsRegistered>();
}

SceneRegistry ReflectSceneComponents(flecs::world& world) {
    SceneRegistry types;
    world.each(world.id<SceneData>(), [&](flecs::entity type) {
        std::string path = type.path("::", "").c_str();
        // Preserve the original short keys for built-in scene components.
        SceneComponent component{path.starts_with("slop::") ? path.substr(6) : path, path, {}};
        for (int i = 0; auto* member = ecs_struct_get_nth_member(world, type, i); ++i)
            component.Fields.push_back({member->name, FieldType(world, *member)});
        if (component.Fields.empty() && !ecs_id_is_tag(world, type))
            throw std::runtime_error("Missing scene reflection for " + path);
        types.push_back(std::move(component));
    });
    std::ranges::sort(types, {}, &SceneComponent::Name);
    if (std::ranges::adjacent_find(types, {}, &SceneComponent::Name) != types.end())
        throw std::runtime_error("Conflicting scene component names");
    return types;
}

const SceneRegistry& ComponentRegistry() {
    static const SceneRegistry builtins = [] {
        flecs::world world;
        world.import<CoreModule>();
        RegisterSceneComponents(world);
        return ReflectSceneComponents(world);
    }();
    return builtins;
}

flecs::entity_t SceneComponent::Id(const flecs::world& world) const {
    auto type = world.lookup(Path.c_str());
    if (!type || !type.has<SceneData>() || ecs_id_is_tag(world, type) != Fields.empty())
        throw std::runtime_error("Unregistered scene component: " + Path);
    return type.id();
}

const SceneComponent& FindSceneComponent(std::string_view name, const SceneRegistry& types) {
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

SceneFields SceneComponent::Read(flecs::entity entity) const {
    auto world = entity.world();
    auto id = Id(world);
    if (Fields.empty())
        return {};
    auto* bytes = static_cast<const std::byte*>(ecs_get_id(world, entity, id));
    if (!bytes)
        throw std::logic_error("Entity lacks " + Name);
    SceneFields fields;
    for (const auto& field : Fields) {
        const auto& member = Meta(world, id, field);
        auto* ptr = bytes + member.offset;
        if (member.type == world.id<BodyType>()) {
            const auto type = *reinterpret_cast<const BodyType*>(ptr);
            fields.emplace(field.Name, std::string(type == BodyType::STATIC ? "STATIC" :
                type == BodyType::DYNAMIC ? "DYNAMIC" : "KINEMATIC"));
            continue;
        }
        if (member.type == world.id<LayoutDirection>()) {
            const auto direction = *reinterpret_cast<const LayoutDirection*>(ptr);
            fields.emplace(field.Name, std::string(direction == LayoutDirection::HORIZONTAL
                                                      ? "HORIZONTAL" : "VERTICAL"));
            continue;
        }
        std::visit(
            [&](auto value) {
                fields.emplace(field.Name, *reinterpret_cast<const decltype(value)*>(ptr));
            },
            field.Type);
    }
    return fields;
}

void SceneComponent::Write(flecs::entity entity, const SceneFields& fields) const {
    auto world = entity.world();
    auto id = Id(world);
    if (Fields.empty() && !fields.empty())
        throw std::runtime_error("Tag cannot contain fields: " + Name);
    if (!ecs_owns_id(world, entity, id))
        entity.add(id);
    if (Fields.empty())
        return;
    auto* bytes = static_cast<std::byte*>(ecs_get_mut_id(world, entity, id));
    for (const auto& [name, value] : fields) {
        const auto& field = Field(name);
        if (field.Type.index() != value.index())
            throw std::runtime_error("Invalid field: " + Name + "." + name);
        const auto& member = Meta(world, id, field);
        auto* ptr = bytes + member.offset;
        if (member.type == world.id<BodyType>()) {
            const auto& type = std::get<std::string>(value);
            if (type != "STATIC" && type != "KINEMATIC" && type != "DYNAMIC")
                throw std::runtime_error("Invalid RigidBody3D type: " + type);
            *reinterpret_cast<BodyType*>(ptr) = type == "STATIC" ? BodyType::STATIC :
                type == "DYNAMIC" ? BodyType::DYNAMIC : BodyType::KINEMATIC;
            continue;
        }
        if (member.type == world.id<LayoutDirection>()) {
            const auto& direction = std::get<std::string>(value);
            if (direction != "HORIZONTAL" && direction != "VERTICAL")
                throw std::runtime_error("Invalid StackLayout direction: " + direction);
            *reinterpret_cast<LayoutDirection*>(ptr) = direction == "HORIZONTAL"
                ? LayoutDirection::HORIZONTAL : LayoutDirection::VERTICAL;
            continue;
        }
        std::visit([&](auto v) { *reinterpret_cast<decltype(v)*>(ptr) = v; }, value);
    }
    ecs_modified_id(world, entity, id);
}

void ApplySceneComponents(flecs::entity entity, const SceneComponents& components,
                          const SceneRegistry& types) {
    for (const auto& [name, fields] : components)
        FindSceneComponent(name, types).Write(entity, fields);
}

SceneComponents CaptureSceneComponents(flecs::entity entity, const SceneRegistry& types) {
    SceneComponents result;
    for (const auto& type : types)
        if (ecs_owns_id(entity.world(), entity, type.Id(entity.world())))
            result.emplace(type.Name, type.Read(entity));
    return result;
}
} // namespace slop
