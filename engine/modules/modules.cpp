#include "engine/modules/modules.h"

#include "engine/ecs/pipeline.h"
#include "engine/systems/fly_camera_system.h"
#include "engine/systems/localization_system.h"
#include "engine/systems/sprite_animation_system.h"
#include "engine/systems/transform_system.h"
#include "engine/systems/ui_input_system.h"
#include "engine/systems/ui_layout_system.h"
#include "engine/systems/ui_render_system.h"

namespace slop {

CoreModule::CoreModule(flecs::world& ecs) {
    detail::ConfigurePipeline(ecs);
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
    ecs.import<CoreModule>();
    TransformSystem::Register(ecs);
}

CameraModule::CameraModule(flecs::world& ecs) {
    ecs.import<CoreModule>();
    ecs.system<>().kind<phase::CameraControl>().immediate().run([](flecs::iter& it) {
        auto world = it.world().get_world();
        GuardCallback(it, [&] { FlyCameraSystem::Update(world, it.delta_time()); });
    });
}

AnimationModule::AnimationModule(flecs::world& ecs) {
    ecs.import<CoreModule>();
    SpriteAnimationSystem::Register(ecs);
}

RenderModule::RenderModule(flecs::world& ecs) {
    ecs.import<TransformModule>();
    Rendering.Register(ecs);
}

UIModule::UIModule(flecs::world& ecs) {
    ecs.import<CoreModule>();
    const auto& resources = ecs.get<Resources>();
    ecs.emplace<UILayoutSystem>(resources.Canvas);
    ecs.system<>().kind<phase::UILayout>().immediate().run([](flecs::iter& it) {
        auto world = it.world().get_world();
        GuardCallback(it, [&] { world.get_mut<UILayoutSystem>().Update(world); });
    });
    if (resources.Controls) {
        ecs.emplace<UIInputSystem>(resources.Canvas, *resources.Controls);
        ecs.system<>().kind<phase::UIInput>().immediate().run([](flecs::iter& it) {
            auto world = it.world().get_world();
            GuardCallback(it, [&] { world.get_mut<UIInputSystem>().Update(world); });
        });
    }
    ecs.emplace<UIRenderSystem>(resources.Canvas);
    ecs.system<>().kind<phase::UIRender>().immediate().run([](flecs::iter& it) {
        auto world = it.world().get_world();
        GuardCallback(it, [&] { world.get_mut<UIRenderSystem>().Update(world); });
    });
}

LocalizationModule::LocalizationModule(flecs::world& ecs) {
    ecs.import<CoreModule>();
    LocalizationSystem(ecs.get<Resources>().Catalog).Register(ecs);
}

} // namespace slop
