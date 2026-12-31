#include "engine/modules/modules.h"

#include "engine/assets/animation_clip.h"
#include "engine/assets/asset_manager.h"
#include "engine/audio/audio_system.h"
#include "engine/components/audio_source.h"
#include "engine/components/particle_emitter_2d.h"
#include "engine/components/button_motion.h"
#include "engine/components/sprite_renderer.h"
#include "engine/components/transform.h"
#include "engine/core/logger.h"
#include "engine/ecs/pipeline.h"
#include "engine/renderer/particle_system_2d.h"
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

    // Type metadata is available even in preview worlds without a mixer or canvas.
    ecs.component<PlayAudio>().add<AnimationEventTag>();
    ecs.component<PauseAudio>().add<AnimationEventTag>();
    ecs.component<StopAudio>().add<AnimationEventTag>();
    ecs.component<PlayAudioCue>().member(&PlayAudioCue::Cue, "Cue").add<AnimationEventTag>();
    ecs.component<EmitParticles>().add<AnimationEventTag>();

    detail::ConfigurePipeline(ecs);
    auto begin = ecs.entity<phase::BeginFrame>().add(flecs::Phase);
    auto camera = ecs.entity<phase::CameraControl>().add(flecs::Phase).depends_on(begin);
    auto gameplay = ecs.entity<phase::Gameplay>().add(flecs::Phase).depends_on(camera);
    auto localization = ecs.entity<phase::Localization>().add(flecs::Phase).depends_on(gameplay);
    auto animation = ecs.entity<phase::Animation>().add(flecs::Phase).depends_on(localization);
    auto physics_2d = ecs.entity<phase::Physics2D>().add(flecs::Phase).depends_on(animation);
    auto physics_3d = ecs.entity<phase::Physics3D>().add(flecs::Phase).depends_on(physics_2d);
    auto transform = ecs.entity<phase::Transform>().add(flecs::Phase).depends_on(physics_3d);
    auto layout = ecs.entity<phase::UILayout>().add(flecs::Phase).depends_on(transform);
    auto input = ecs.entity<phase::UIInput>().add(flecs::Phase).depends_on(layout);
    auto audio = ecs.entity<phase::Audio>().add(flecs::Phase).depends_on(input);
    auto extract = ecs.entity<phase::RenderExtract>().add(flecs::Phase).depends_on(audio);
    auto ui = ecs.entity<phase::UIRender>().add(flecs::Phase).depends_on(extract);
    ecs.entity<phase::Overlay>().add(flecs::Phase).depends_on(ui);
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

namespace {
struct ParticlePlayback {
    ParticleSystem2D Particles;
    std::vector<flecs::entity_t> Pending;
    float Time = 0;
};
} // namespace

ParticleModule::ParticleModule(flecs::world& ecs) {
    ecs.import<TransformModule>();
    auto& canvas = ecs.get<Resources>().Canvas;
    ecs.emplace<ParticlePlayback>();
    auto& playback = ecs.get_mut<ParticlePlayback>();
    // Animation runs before Transform. Resolve each origin after this frame's hierarchy update.
    ecs.observer<const ParticleEmitter2D>().with(flecs::Any).event<EmitParticles>().each(
        [&playback](flecs::entity entity, const ParticleEmitter2D&) {
            playback.Pending.push_back(entity.id());
        });
    ecs.system<>().kind<phase::RenderExtract>().run([&playback, &canvas](flecs::iter& it) {
        GuardCallback(it, [&] {
            playback.Time += it.delta_time();
            const auto world = it.world();
            for (auto id : playback.Pending) {
                if (!world.is_alive(id))
                    continue;
                const auto entity = world.entity(id);
                const auto* emitter = entity.try_get<ParticleEmitter2D>();
                const auto* pose = entity.try_get<Transform>();
                if (emitter && pose && emitter->LoadError.empty())
                    playback.Particles.Emit(emitter->Particle, glm::vec2(pose->WorldMatrix[3]),
                                            playback.Time);
            }
            playback.Pending.clear();
            playback.Particles.Draw(canvas, playback.Time);
        });
    });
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
