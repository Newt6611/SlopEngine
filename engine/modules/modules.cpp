#include "engine/modules/modules.h"

#include "engine/ecs/world.h"
#include "engine/systems/fly_camera_system.h"
#include "engine/systems/localization_system.h"
#include "engine/systems/sprite_animation_system.h"
#include "engine/systems/transform_system.h"
#include "engine/systems/ui_input_system.h"
#include "engine/systems/ui_layout_system.h"
#include "engine/systems/ui_render_system.h"

namespace slop {

CoreModule::CoreModule(flecs::world& ecs) {
    auto begin = ecs.entity<phase::BeginFrame>().add(flecs::Phase);
    auto camera = ecs.entity<phase::CameraControl>().add(flecs::Phase).depends_on(begin);
    auto gameplay = ecs.entity<phase::Gameplay>().add(flecs::Phase).depends_on(camera);
    auto localization = ecs.entity<phase::Localization>().add(flecs::Phase).depends_on(gameplay);
    auto animation = ecs.entity<phase::Animation>().add(flecs::Phase).depends_on(localization);
    auto transform = ecs.entity<phase::Transform>().add(flecs::Phase).depends_on(animation);
    auto layout = ecs.entity<phase::UILayout>().add(flecs::Phase).depends_on(transform);
    auto input = ecs.entity<phase::UIInput>().add(flecs::Phase).depends_on(layout);
    auto extract = ecs.entity<phase::RenderExtract>().add(flecs::Phase).depends_on(input);
    auto ui = ecs.entity<phase::UIRender>().add(flecs::Phase).depends_on(extract);
    ecs.entity<phase::RenderSubmit>().add(flecs::Phase).depends_on(ui);
}

TransformModule::TransformModule(flecs::world& ecs) {
    detail::Context(ecs).Owner.AddSystem<TransformSystem>();
}

CameraModule::CameraModule(flecs::world& ecs) {
    detail::Context(ecs).Owner.AddSystem<FlyCameraSystem>();
}

AnimationModule::AnimationModule(flecs::world& ecs) {
    detail::Context(ecs).Owner.AddSystem<SpriteAnimationSystem>();
}

RenderModule::RenderModule(flecs::world& ecs)
    : Rendering(detail::Context(ecs).Owner.AddSystem<RenderSystem>()) {
    ecs.import<TransformModule>();
}

UIModule::UIModule(flecs::world& ecs) {
    auto& world = detail::Context(ecs).Owner;
    const auto& resources = ecs.get<Resources>();
    world.AddSystem<UILayoutSystem>(resources.Canvas);
    world.AddSystem<UIInputSystem>(resources.Canvas, resources.Controls);
    world.AddSystem<UIRenderSystem>(resources.Canvas);
}

LocalizationModule::LocalizationModule(flecs::world& ecs) {
    detail::Context(ecs).Owner.AddSystem<LocalizationSystem>(ecs.get<Resources>().Catalog);
}

} // namespace slop
