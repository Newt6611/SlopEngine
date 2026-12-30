#include "bloom_pipeline.h"
#include "engine/app/app.h"
#include "engine/assets/asset_manager.h"
#include "engine/core/logger.h"
#include "engine/input/sdl_input.h"
#include "engine/renderer/canvas_2d.h"
#include "engine/renderer/particle_system_2d.h"
#include "engine/renderer/renderer.h"
#include "engine/rhi/device.h"
#include "engine/window/sdl_window.h"

#include <SDL3/SDL_main.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <exception>
#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>
#include <memory>
#include <numbers>
#include <optional>
#include <random>

namespace {
using glm::vec2;
using glm::vec3;
using slop::Key;
using slop::MouseButton;
using slop::ParticleFrame2D;

constexpr float tau = 2.f * std::numbers::pi_v<float>;
constexpr vec3 gold{1.f, 0.48f, 0.045f};
constexpr vec2 sky{1280, 720};
constexpr std::array names{"Random", "Cascade", "Galaxy", "Heart", "Willow", "Sakura", "DNA"};

vec2 Direction(float angle) { return {std::cos(angle), std::sin(angle)}; }
vec3 Spectrum(float phase) {
    return 0.52f + 0.48f * glm::cos(vec3{phase, phase - 2.1f, phase + 2.1f});
}

class Playground {
public:
    void Update(const slop::Input& input, const slop::Canvas2D& canvas, float dt);
    void Draw(slop::Canvas2D& canvas, slop::Font& font);

private:
    ParticleFrame2D Spark(vec2 center, float size, vec3 color, float alpha) const;
    void Firework(vec2 origin, int shape);
    void Nova(vec2 origin, float power);
    void Meteors();

    slop::ParticleSystem2D particles;
    std::mt19937 random{std::random_device{}()};
    int mode = 0;
    float now = 0;
    std::optional<float> pressed;
    vec2 cursor{};
    float pull = 0;
    vec2 hole{};
};

ParticleFrame2D Playground::Spark(vec2 center, float size, vec3 color, float alpha) const {
    // Apply the moving vortex at sample time so it catches earlier bursts too.
    if (pull > 0) {
        const vec2 delta = center - hole;
        const float radius = glm::length(delta);
        const float weight = pull * (1.f - glm::smoothstep(240.f, 520.f, radius));
        // Leave a dark core and wind the captured sparks into a rotating disk.
        const float angle = weight * (4.f + radius * 0.012f);
        const float orbit = glm::mix(radius, 36.f + 0.27f * radius, weight);
        const vec2 axis = Direction(angle);
        const vec2 direction = radius > 0.f ? delta / radius : vec2{1, 0};
        center = hole + (axis * direction.x + vec2{-axis.y, axis.x} * direction.y) * orbit;
    }
    return {center - size * 0.5f, vec2{size}, {color * 4.f, alpha}};
}

void Playground::Firework(vec2 origin, int shape) {
    const float phase = now;
    const vec3 color = Spectrum(phase * 3.f);
    constexpr int rays = 120;
    constexpr int samples = 9;
    constexpr float duration = 1.8f;
    const auto position = [=](int ray, float t) {
        const float u = float(ray) / rays;
        const float a = tau * u;
        const float expand = 1.f - std::exp(-6.f * t);
        const float fall = 180.f * t * t;
        const float jitter = std::sin(ray * 37.71f + ray * ray * 0.24f);
        switch (shape) {
        case 2: { // Two rotating arms
            const float r = (ray / 2) / 60.f;
            return Direction(r * 9.f + t * 5.f + (ray % 2) * tau / 2) * (r * 240.f * expand);
        }
        case 3: {
            const float x = std::sin(a);
            const float y =
                -13 * std::cos(a) + 5 * std::cos(2 * a) + 2 * std::cos(3 * a) + std::cos(4 * a);
            return vec2{16 * x * x * x, y} * (11.f * expand + t * t * jitter);
        }
        case 4:
            return Direction(a + phase) * ((165.f + 45.f * jitter) * expand) +
                   vec2{0, fall * 1.85f - 110.f * expand};
        case 5:
            return Direction(a - t * 0.5f) * ((120.f + 72.f * std::cos(5 * a)) * expand) +
                   vec2{jitter * fall * 0.3f, fall * 0.6f};
        case 6:
            return vec2{80.f * std::sin(3 * a + t * 7.f + (ray % 2) * tau / 2),
                        (u - 0.5f) * 440.f} *
                   expand;
        default:
            return Direction(a + phase) * ((ray % 2 ? 140.f + 30.f * jitter : 230.f) * expand) +
                   vec2{0, fall};
        }
    };
    particles.Emit(rays * samples, now, duration, [=, this](int i, float age) {
        const int ray = i / samples;
        const int tail = i % samples;
        const float t = age - tail * (shape == 4 ? 0.018f : 0.008f);
        if (t < 0)
            return ParticleFrame2D{};
        const float fade = (1.f - age * age) * (1.f - float(tail) / samples);
        vec3 tint = ray % 2 ? gold : color;
        if (shape == 2)
            tint = Spectrum(ray * 0.04f + phase);
        if (shape == 3 || shape == 5)
            tint = {1.f, 0.025f + 0.22f * age, shape == 3 ? 0.1f : 0.48f};
        if (shape == 4)
            tint = gold;
        if (shape == 6)
            tint = ray % 2 ? vec3{0.01f, 0.8f, 1.f} : vec3{0.6f, 0.04f, 1.f};
        return Spark(origin + position(ray, t), 1.f + 3.5f * fade, tail == 0 ? tint + 0.28f : tint,
                     fade);
    });

    if (shape != 1)
        return;
    constexpr float split = 0.4f;
    for (int ray = 0; ray < rays; ray += rays / 6) {
        const auto point = origin + position(ray, split);
        particles.Emit(24, now + split * duration, 0.8f, [=, this](int j, float age) {
            const auto offset = Direction(j * 2.4f) * (35.f + j) * age;
            return Spark(point + offset + vec2{0, 90.f * age * age}, 4.f - 3.f * age,
                         j % 2 ? gold : color, 1.f - age);
        });
    }
}

void Playground::Nova(vec2 origin, float power) {
    const float phase = now;
    particles.Emit(1200, now, 1.5f, [=, this](int i, float t) {
        const bool ring = i < 420;
        const float speed = ring ? 480.f : 260.f + 200.f * std::sin(i * 31.f);
        const float r = power * speed * (1.f - std::exp(-4.f * t));
        const vec3 tint = ring ? vec3{0.24f, 0.75f, 1.f} : Spectrum(i * 0.1f + phase);
        return Spark(origin + Direction(i * 2.4f) * r, (ring ? 4.f : 6.f) * (1.f - t), tint,
                     1.f - t);
    });
}

void Playground::Meteors() {
    for (int i = 0; i < 36; ++i) {
        const vec2 start{std::uniform_real_distribution<float>(0, sky.x + 520)(random), 0};
        particles.Emit(50, now + i * 0.045f, 1.3f, [=, this](int j, float age) {
            const float t = age - j * 0.004f;
            const float fade = 1.f - j / 50.f;
            return Spark(start + vec2{-650, 920} * t, 5.f * fade, Spectrum(3.4f + i * 0.05f), fade);
        });
    }
}

void Playground::Update(const slop::Input& input, const slop::Canvas2D& canvas, float dt) {
    now += dt;
    constexpr std::array keys{Key::NUM_1, Key::NUM_2, Key::NUM_3,
                              Key::NUM_4, Key::NUM_5, Key::NUM_6};
    for (int i = 0; i < int(keys.size()); ++i)
        if (input.GetKeyPressed(keys[i]))
            mode = mode == i + 1 ? 0 : i + 1;
    if (input.GetKeyPressed(Key::SPACE))
        Meteors();

    const auto mouse = canvas.ToCanvas(input.GetMousePosition());
    if (!input.HasMouseFocus() || !mouse) {
        pressed.reset();
        pull = 0;
        return;
    }
    cursor = *mouse;
    const float phase = now * 91.f;
    const auto color = Spectrum(now * 4.f);
    particles.Emit(3, now, 0.6f, [=, this, origin = cursor](int i, float age) {
        const auto drift = Direction(phase + i * tau / 3) * (35.f * age);
        return Spark(origin + drift + vec2{0, 50.f * age * age}, 5.f - 4.f * age, color, 1.f - age);
    });

    if (input.GetMouseButtonPressed(MouseButton::LEFT))
        pressed = now;
    if (pressed) {
        const float held = now - *pressed;
        if (input.GetMouseButtonReleased(MouseButton::LEFT)) {
            if (held >= 0.32f)
                Nova(cursor, std::min(1.6f, 0.55f + held * 0.65f));
            else
                Firework(cursor, mode ? mode : std::uniform_int_distribution<int>(1, 6)(random));
            pressed.reset();
        } else if (held > 0.12f) {
            particles.Emit(6, now, 0.42f, [=, this](int i, float age) {
                const float r = (1.f - age) * std::min(250.f, 60.f + held * 130.f);
                return Spark(cursor + Direction(phase + i * tau / 6 + age * 1.8f) * r,
                             2.f + 3.f * age, color, age);
            });
        }
    }

    if (input.GetMouseButtonDown(MouseButton::RIGHT)) {
        hole = cursor;
        pull = std::min(1.f, pull + dt * 1.8f);
        particles.Emit(10, now, 0.9f, [=, this](int i, float age) {
            const float r = 220.f * (1.f - age) * (1.f - age);
            const auto orbit = Direction(phase + i * 2.4f + age * 7.f) * r;
            return Spark(hole + orbit, 3.f, i % 2 ? gold : vec3{0.42f, 0.1f, 1.f}, 1.f - age * age);
        });
    } else {
        if (input.GetMouseButtonReleased(MouseButton::RIGHT))
            Nova(cursor, 0.85f);
        pull = std::max(0.f, pull - dt * 5.f);
    }
}

void Playground::Draw(slop::Canvas2D& canvas, slop::Font& font) {
    for (int i = 0; i < 360; ++i) {
        const vec2 point{(i * 823) % 1280 * 1.f, (i * i * 13 + i * 73) % 719 * 1.f};
        const float light = 0.55f + 0.35f * std::sin(now * 2.f + i);
        canvas.FillRect(point, vec2{i % 7 ? 1.f : 2.f}, {0.32f, 0.48f, 0.9f, light});
    }
    particles.Draw(canvas, now);
    constexpr glm::vec4 text{0.38f, 0.55f, 0.86f, 1.f};
    canvas.DrawText(font, names[mode], {24, 20}, text);
    canvas.DrawText(font, "1 Cascade    2 Galaxy    3 Heart    4 Willow    5 Sakura    6 DNA",
                    {1256, 20}, text, 0.85f, slop::TextAlign::RIGHT);
    canvas.DrawText(font,
                    "Click to burst     /     Hold left to charge     /     Hold right for a black "
                    "hole     /     Space for meteors",
                    {640, 675}, text, 0.85f, slop::TextAlign::CENTER);
}
} // namespace

int main(int, char**) {
    try {
        slop::SDLWindow window({.Title = "Slop Engine | Cosmic Particle Playground",
                                .Width = 1280,
                                .Height = 720,
                                .Resizable = true});
        slop::SDLInput input(window);
        auto device = slop::CreateDevice();
        auto swapchain = device->CreateSwapchain(window);
        slop::AssetManager assets(*device);
        slop::Renderer renderer(*device, *swapchain, assets, std::make_unique<BloomPipeline>());
        slop::Canvas2D canvas({1280, 720});
        slop::App app(window, input, assets, renderer);
        auto& font = assets.LoadFont("fonts/nunito.ttf", 22);
        Playground playground;
        auto& world = app.GetWorld();
        world.system<>().kind<slop::phase::BeginFrame>().immediate().run([&](flecs::iter& it) {
            slop::GuardCallback(it, [&] { playground.Update(input, canvas, it.delta_time()); });
        });
        world.system<>().kind<slop::phase::Overlay>().immediate().run([&](flecs::iter& it) {
            slop::GuardCallback(it, [&] { playground.Draw(canvas, font); });
        });

        return app.Run({
            .Scene = canvas.GetScene(),
            .View = canvas.GetCamera(),
            .Canvas = &canvas,
            .MaxDeltaTime = 0.1f,
        });
    } catch (const slop::log::FatalError&) {
        return 1;
    } catch (const std::exception& error) {
        slop::log::Error("{}", error.what());
        return 1;
    }
}
