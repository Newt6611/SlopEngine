#include "engine/modules/modules.h"

#include "engine/assets/asset_manager.h"
#include "engine/audio/audio_system.h"
#include "engine/components/audio_source.h"
#include "engine/components/button_motion.h"
#include "engine/components/sprite_renderer.h"
#include "engine/components/transform.h"
#include "engine/core/logger.h"
#include "engine/ecs/pipeline.h"
#include "engine/systems/animation_system.h"
#include "engine/systems/fly_camera_system.h"
#include "engine/systems/localization_system.h"
#include "engine/systems/sprite_animation_system.h"
#include "engine/systems/transform_system.h"
#include "engine/systems/ui_input_system.h"
#include "engine/systems/ui_layout_system.h"
#include "engine/systems/ui_render_system.h"

namespace slop {

CoreModule::CoreModule(flecs::world& ecs) {
    ecs.component<std::string>()
        .opaque(flecs::String)
        .serialize([](const flecs::serializer* out, const std::string* value) {
            const char* text = value->c_str();
            return out->value(flecs::String, &text);
        })
        .assign_string([](std::string* value, const char* text) { *value = text; });
    ecs.component<glm::vec2>().member(&glm::vec2::x, "x").member(&glm::vec2::y, "y");
    ecs.component<glm::vec3>()
        .member(&glm::vec3::x, "x")
        .member(&glm::vec3::y, "y")
        .member(&glm::vec3::z, "z");
    ecs.component<glm::vec4>()
        .member(&glm::vec4::x, "x")
        .member(&glm::vec4::y, "y")
        .member(&glm::vec4::z, "z")
        .member(&glm::vec4::w, "w");
    ecs.component<glm::quat>()
        .member(&glm::quat::x, "x")
        .member(&glm::quat::y, "y")
        .member(&glm::quat::z, "z")
        .member(&glm::quat::w, "w");

    detail::ConfigurePipeline(ecs);
    auto begin = ecs.entity<phase::BeginFrame>().add(flecs::Phase);
    auto camera = ecs.entity<phase::CameraControl>().add(flecs::Phase).depends_on(begin);
    auto gameplay = ecs.entity<phase::Gameplay>().add(flecs::Phase).depends_on(camera);
    auto localization = ecs.entity<phase::Localization>().add(flecs::Phase).depends_on(gameplay);
    auto animation = ecs.entity<phase::Animation>().add(flecs::Phase).depends_on(localization);
    auto transform = ecs.entity<phase::Transform>().add(flecs::Phase).depends_on(animation);
    auto layout = ecs.entity<phase::UILayout>().add(flecs::Phase).depends_on(transform);
    auto input = ecs.entity<phase::UIInput>().add(flecs::Phase).depends_on(layout);
    auto audio = ecs.entity<phase::Audio>().add(flecs::Phase).depends_on(input);
    auto extract = ecs.entity<phase::RenderExtract>().add(flecs::Phase).depends_on(audio);
    auto ui = ecs.entity<phase::UIRender>().add(flecs::Phase).depends_on(extract);
    auto overlay = ecs.entity<phase::Overlay>().add(flecs::Phase).depends_on(ui);
    ecs.entity<phase::RenderSubmit>().add(flecs::Phase).depends_on(overlay);
}

TransformModule::TransformModule(flecs::world& ecs) {
    ecs.import<CoreModule>();
    // WorldMatrix and WorldRotation are derived by TransformSystem.
    ecs.component<Transform>()
        .member(&Transform::Position, "Position")
        .member(&Transform::Rotation, "Rotation")
        .member(&Transform::Scale, "Scale");
    TransformSystem::Register(ecs);
}

CameraModule::CameraModule(flecs::world& ecs) {
    ecs.import<CoreModule>();
    ecs.system<>().kind<phase::CameraControl>().immediate().run([](flecs::iter& it) {
        auto world = it.world().get_world();
        GuardCallback(it, [&] { FlyCameraSystem::Update(world, it.delta_time()); });
    });
}

AudioModule::AudioModule(flecs::world& ecs) {
    ecs.import<CoreModule>();
    ecs.component<AudioSource>()
        .member(&AudioSource::Volume, "Volume")
        .member(&AudioSource::Pitch, "Pitch")
        .member(&AudioSource::Pan, "Pan")
        .member(&AudioSource::Loop, "Loop")
        .member(&AudioSource::PlayOnAwake, "PlayOnAwake")
        .member(&AudioSource::Bus, "Bus");
    const auto* limits = ecs.try_get<OneShotLimits>();
    ecs.emplace<AudioSystem>(limits ? *limits : OneShotLimits{});
    auto& audio = ecs.get_mut<AudioSystem>();
    audio.Register(ecs);
    ecs.id<Resources>();
    ecs.observer().with(flecs::Any).event<PlayAudioCue>().each(
        [&audio](flecs::iter& it, std::size_t) {
            const auto* request = it.param<PlayAudioCue>();
            if (!request)
                return;
            const auto* resources = it.world().try_get<Resources>();
            if (!resources) {
                log::Warn("PlayAudioCue '{}' requires AudioModule::Resources", request->Cue);
                return;
            }
            try {
                audio.PlayOneShot(resources->Assets.GetAudioCue(request->Cue));
            } catch (const std::runtime_error& error) {
                log::Warn("Cannot play audio cue: {}", error.what());
            }
        });
}

AnimationModule::AnimationModule(flecs::world& ecs) {
    ecs.import<CoreModule>();
    SpriteAnimationSystem::Register(ecs);
    AnimationSystem::Register(ecs);
}

// Both UI-only canvases and world renderers need this step after pointer input.
// Flecs imports the module once even when a world uses both.
struct ButtonMotionModule {
    explicit ButtonMotionModule(flecs::world& ecs) {
        ecs.system<ButtonMotion, const Button>().kind<phase::RenderExtract>().each(
            [](flecs::iter& it, std::size_t, ButtonMotion& motion, const Button& button) {
                motion.Advance(button, it.delta_time());
            });
    }
};

RenderModule::RenderModule(flecs::world& ecs) {
    ecs.import<TransformModule>();
    ecs.import<ButtonMotionModule>();
    ecs.component<SpriteRenderer>().member(&SpriteRenderer::Color, "Color");
    Rendering.Register(ecs);
}

UIModule::UIModule(flecs::world& ecs) {
    ecs.import<CoreModule>();
    ecs.import<ButtonMotionModule>();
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
