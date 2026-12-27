#include "engine/app/app.h"
#include "engine/assets/asset_manager.h"
#include "engine/core/logger.h"
#include "engine/input/sdl_input.h"
#include "engine/renderer/canvas_2d.h"
#include "engine/renderer/particle_system_2d.h"
#include "engine/renderer/render_pipeline_2d.h"
#include "engine/renderer/renderer.h"
#include "engine/rhi/device.h"
#include "engine/window/sdl_window.h"

#include <SDL3/SDL_main.h>

#include <array>
#include <cmath>
#include <exception>
#include <memory>
#include <numbers>

namespace {
constexpr glm::vec3 gold{1.f, 0.56f, 0.08f};

glm::vec2 Direction(float angle) { return {std::cos(angle), std::sin(angle)}; }

slop::ParticleFrame2D Spark(glm::vec2 center, float size, glm::vec3 color, float alpha) {
    return {center - size * 0.5f, glm::vec2{size}, {color, alpha}};
}

void Firework(slop::ParticleSystem2D& particles, glm::vec2 origin, float now, glm::vec3 color) {
    constexpr int rays = 72;
    constexpr int samples = 10;
    constexpr float duration = 1.6f;
    const auto position = [=](int ray, float t) {
        const float angle = now + ray * (2.f * std::numbers::pi_v<float> / rays);
        const float radius = ray % 2 == 0 ? 230.f : 140.f + 30.f * std::sin(ray * 7.f);
        const float distance = radius * (1.f - std::exp(-4.f * t));
        return origin + Direction(angle) * distance + glm::vec2{0, 170.f * t * t};
    };

    // Each ray leaves a tapered trail sampled along the same falling arc.
    particles.Emit(rays * samples, now, duration, [=](int index, float age) {
        const int ray = index / samples;
        const int tail = index % samples;
        const float t = age - tail * 0.008f;
        if (t < 0)
            return slop::ParticleFrame2D{};

        const float fade = (1.f - age * age) * (1.f - float(tail) / samples);
        const auto tint = ray % 2 == 0 ? color : gold;
        return Spark(position(ray, t), 1.f + 4.f * fade, tail == 0 ? glm::vec3{1.f} : tint, fade);
    });

    // Split six outer sparks into smaller bursts when they reach the rim.
    constexpr float split = 0.4f;
    for (int ray = 0; ray < rays; ray += rays / 6) {
        const auto point = position(ray, split);
        particles.Emit(24, now + split * duration, 0.8f, [=](int j, float age) {
            const auto offset = Direction(j * 2.4f) * (35.f + j) * age;
            return Spark(point + offset + glm::vec2{0, 90.f * age * age}, 4.f - 3.f * age,
                         j % 2 ? gold : color, 1.f - age);
        });
    }
}
} // namespace

int main(int, char**) {
    try {
        slop::SDLWindow window({.Title = "Slop Engine | Fireworks - Left click to burst",
                                .Width = 1280,
                                .Height = 720,
                                .Resizable = true});
        slop::SDLInput input(window);
        auto device = slop::CreateDevice(slop::Backend::SDL);
        auto swapchain = device->CreateSwapchain(window);
        slop::AssetManager assets(*device);
        slop::Renderer renderer(*device, *swapchain, assets,
                                std::make_unique<slop::RenderPipeline2D>());
        slop::Canvas2D canvas({1280, 720});
        slop::App app(window, input, assets, renderer);
        slop::ParticleSystem2D particles;
        constexpr std::array palette{glm::vec3{0.05f, 0.85f, 1.f}, glm::vec3{1.f, 0.06f, 0.32f},
                                     glm::vec3{0.38f, 0.15f, 1.f}, glm::vec3{0.1f, 1.f, 0.45f}};
        std::size_t next_color = 0;
        float now = 0;
        const auto update = [&](float dt) {
            now += dt;
            if (!input.HasMouseFocus())
                return;
            const auto mouse = canvas.ToCanvas(input.GetMousePosition());
            if (!mouse)
                return;

            particles.Emit(2, now, 0.45f, [origin = *mouse, angle = now * 91.f](int i, float age) {
                const auto drift = Direction(angle + i * std::numbers::pi_v<float>) * (30.f * age);
                return Spark(origin + drift + glm::vec2{0, 52.f * age * age}, 4.f - 3.f * age, gold,
                             1.f - age);
            });
            if (input.GetMouseButtonPressed(slop::MouseButton::LEFT)) {
                Firework(particles, *mouse, now, palette[next_color]);
                next_color = (next_color + 1) % palette.size();
            }
        };

        return app.Run({
            .Scene = canvas.GetScene(),
            .View = canvas.GetCamera(),
            .Canvas = &canvas,
            .MaxDeltaTime = 0.1f,
            .BeforeUpdate = update,
            .DrawOverlay = [&] { particles.Draw(canvas, now); },
        });
    } catch (const slop::log::FatalError&) {
        return 1;
    } catch (const std::exception& error) {
        slop::log::Error("{}", error.what());
        return 1;
    }
}
