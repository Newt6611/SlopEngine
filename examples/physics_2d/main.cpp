#include "engine/app/app.h"
#include "engine/assets/asset_manager.h"
#include "engine/camera/camera.h"
#include "engine/components/box_collider_2d.h"
#include "engine/components/circle_collider_2d.h"
#include "engine/components/physics_material_2d.h"
#include "engine/components/rigid_body_2d.h"
#include "engine/components/scene_2d.h"
#include "engine/components/transform.h"
#include "engine/core/logger.h"
#include "engine/input/sdl_input.h"
#include "engine/modules/modules.h"
#include "engine/physics/overlap_2d.h"
#include "engine/physics/physics_debug_draw_2d.h"
#include "engine/physics/raycast_2d.h"
#include "engine/renderer/render_pipeline_2d.h"
#include "engine/renderer/renderer.h"
#include "engine/rhi/device.h"
#include "engine/window/sdl_window.h"

#include <SDL3/SDL_main.h>

#include <array>
#include <exception>
#include <memory>
#include <optional>
#include <vector>

namespace {

constexpr glm::vec4 box_border{.02f, .04f, .09f, 1};

flecs::entity AddBox(flecs::world& world, slop::BodyType type, glm::vec2 position, glm::vec2 size,
                     float angle, glm::vec4 color) {
    return world.entity()
        .set<slop::Transform>(
            {.Position = {position, 0}, .Rotation = glm::angleAxis(angle, glm::vec3(0, 0, 1))})
        .set<slop::RigidBody2D>({.Type = type})
        .set<slop::BoxCollider2D>({.Size = size})
        .set<slop::Rectangle2D>({.Size = size,
                                 .Color = color,
                                 .CornerRadius = .05f,
                                 .BorderWidth = .035f,
                                 .BorderColor = box_border});
}

flecs::entity AddBall(flecs::world& world, float x, float restitution, glm::vec4 color,
                      slop::CollisionFilter2D filter = {}) {
    constexpr float radius = .46f;
    return world.entity()
        .set<slop::Transform>({.Position = {x, 0, 0}})
        .set<slop::RigidBody2D>({.Type = slop::BodyType::DYNAMIC})
        .set<slop::CircleCollider2D>({.Radius = radius, .Filter = filter})
        .set<slop::PhysicsMaterial2D>({.Restitution = restitution})
        .set<slop::Circle2D>({.Radius = radius, .Color = color});
}

} // namespace

int main(int, char**) {
    try {
        slop::SDLWindow window({.Title = "Box2D | 1-3 casts, hold Q/E overlap | A/D push, Space "
                                         "jump, S stop, R reset, F6 debug",
                                .Width = 960,
                                .Height = 540,
                                .Resizable = true});
        slop::SDLInput input(window);
        auto device = slop::CreateDevice();
        auto swapchain = device->CreateSwapchain(window);
        slop::AssetManager assets(*device);
        slop::Renderer renderer(*device, *swapchain, assets,
                                std::make_unique<slop::RenderPipeline2D>());
        slop::App app(window, input, assets, renderer);
        auto& world = app.GetWorld();
        world.import<slop::Physics2DModule>();
        const auto& scene =
            world.import<slop::RenderModule>().get_mut<slop::RenderModule>().Rendering.GetScene();

        auto camera = world.entity();
        camera.ensure<slop::Transform>().Position.z = 10;
        camera.ensure<slop::Camera>().SetOrthographic(10.f, .1f, 100.f);
        camera.add<slop::ActiveCamera>();

        constexpr glm::vec4 steel{.23f, .34f, .51f, 1};
        const auto floor = AddBox(world, slop::BodyType::STATIC, {0, -4.4f}, {15, .4f}, 0, steel);
        for (float side : {-1.f, 1.f}) {
            AddBox(world, slop::BodyType::STATIC, {side * 7.3f, -2}, {.4f, 4.4f}, 0, steel);
            // The left ramp is slippery. The right ramp grips the boxes.
            AddBox(world, slop::BodyType::STATIC, {side * 4.2f, -.7f}, {6, .26f}, side * .62f,
                   steel)
                .set<slop::PhysicsMaterial2D>({.Friction = side < 0 ? .05f : 1.f});
        }

        constexpr std::array<glm::vec4, 4> colors{
            {{1, .26f, .15f, 1}, {1, .68f, .12f, 1}, {.07f, .83f, .62f, 1}, {.19f, .54f, 1, 1}}};
        std::array<flecs::entity, 24> boxes{};
        std::array<flecs::entity, 2> balls{};
        constexpr std::uint64_t solid = 1ULL;
        constexpr std::uint64_t player = 1ULL << 1;
        constexpr std::uint64_t sensor = 1ULL << 2;
        constexpr glm::vec4 idle{.25f, .65f, 1.f, .65f};
        auto ring =
            world.entity()
                .set<slop::Transform>({.Position = {-.75f, -1.8f, 0}})
                .add<slop::RigidBody2D>()
                .set<slop::CircleCollider2D>({.Radius = .7f,
                                              .IsTrigger = true,
                                              .Filter = {.Category = sensor, .Mask = player}})
                .set<slop::Circle2D>({.Radius = .7f, .Thickness = .06f, .Color = idle});
        ring.observe<slop::TriggerEnter2D>([](flecs::entity zone, const slop::TriggerEnter2D&) {
            zone.get_mut<slop::Circle2D>().Color = {1.f, .82f, .15f, 1};
        });
        ring.observe<slop::TriggerExit2D>([idle](flecs::entity zone, const slop::TriggerExit2D&) {
            zone.get_mut<slop::Circle2D>().Color = idle;
        });

        constexpr glm::vec4 pink{1.f, .1f, .42f, 1};
        auto reset = [&] {
            ring.get_mut<slop::Circle2D>().Color = idle;
            for (auto ball : balls) {
                if (ball)
                    ball.destruct();
            }
            balls[0] = AddBall(world, -.75f, 0.f, pink, {.Category = player})
                           .add<slop::Force2D>()
                           .add<slop::LinearVelocity2D>();
            balls[0].observe<slop::CollisionEnter2D>(
                [floor](flecs::entity ball, const slop::CollisionEnter2D& hit) {
                    if (hit.Other == floor)
                        ball.get_mut<slop::Circle2D>().Color = {1.f, .72f, .85f, 1};
                });
            balls[0].observe<slop::CollisionExit2D>(
                [floor, pink](flecs::entity ball, const slop::CollisionExit2D& hit) {
                    if (hit.Other == floor)
                        ball.get_mut<slop::Circle2D>().Color = pink;
                });
            balls[1] = AddBall(world, .75f, .9f, {.57f, 1.f, .12f, 1});
            for (auto box : boxes) {
                if (box)
                    box.destruct();
            }
            int index = 0;
            for (float side : {-1.f, 1.f}) {
                for (int row = 0; row < 3; ++row) {
                    for (int column = 0; column < 4; ++column) {
                        const glm::vec2 position{side * (2.6f + column), 1.6f + row};
                        const auto color = colors[(row + column) % colors.size()];
                        boxes[index++] = AddBox(world, slop::BodyType::DYNAMIC, position,
                                                {.72f, .72f}, side * .12f, color);
                    }
                }
            }
        };
        reset();
        constexpr float cast_radius = .35f;
        constexpr glm::vec2 cast_size{1.2f, .4f};
        constexpr glm::vec4 gold{1.f, .82f, .15f, 1.f};
        constexpr glm::vec4 cyan{.1f, 1.f, 1.f, 1.f};
        auto area = world.entity()
                        .add<slop::Transform>()
                        .set<slop::Circle2D>({.Radius = 0, .Thickness = .04f, .Color = cyan})
                        .set<slop::Rectangle2D>({.Size = {0, 0},
                                                 .Color = {0, 1, 1, .08f},
                                                 .BorderWidth = .04f,
                                                 .BorderColor = cyan});
        auto preview = world.entity().add<slop::Transform>();
        world.system<>().kind<slop::phase::Gameplay>().immediate().run([&](flecs::iter& it) {
            slop::GuardCallback(it, [&] {
                if (input.GetKeyPressed(slop::Key::R))
                    reset();

                if (input.GetKeyPressed(slop::Key::F6)) {
                    if (world.has<slop::PhysicsDebugDraw2D>())
                        world.remove<slop::PhysicsDebugDraw2D>();
                    else
                        world.add<slop::PhysicsDebugDraw2D>();
                }

                if (input.GetKeyPressed(slop::Key::NUM_1))
                    preview.remove<slop::Circle2D>().remove<slop::Rectangle2D>();
                if (input.GetKeyPressed(slop::Key::NUM_2))
                    preview.remove<slop::Rectangle2D>().set<slop::Circle2D>(
                        {.Radius = cast_radius, .Thickness = .04f, .Color = gold});
                if (input.GetKeyPressed(slop::Key::NUM_3))
                    preview.remove<slop::Circle2D>().set<slop::Rectangle2D>(
                        {.Size = cast_size,
                         .Color = {1, .82f, .15f, .15f},
                         .BorderWidth = .04f,
                         .BorderColor = gold});

                auto ball = balls[0];
                const int direction =
                    input.GetKeyDown(slop::Key::D) - input.GetKeyDown(slop::Key::A);
                ball.get_mut<slop::Force2D>().Value.x = direction * 5.f;
                if (input.GetKeyPressed(slop::Key::SPACE))
                    ball.emit<slop::ApplyImpulse2D>({{0, 4.f}});
                if (input.GetKeyPressed(slop::Key::S))
                    ball.set<slop::LinearVelocity2D>({{0, 0}});
            });
        });
        auto ray = world.entity().add<slop::Transform>().set<slop::Line2D>(
            {.Thickness = .045f, .Color = gold});
        // Run after body writeback and before the preview's world transform is built.
        world.system<>().kind<slop::phase::Physics2D>().run([&](flecs::iter& it) {
            auto& line = ray.get_mut<slop::Line2D>();
            line.From = glm::vec2(balls[0].get<slop::Transform>().Position);
            line.To = line.From + glm::vec2{0, -5};
            const slop::CollisionFilter2D filter{player, solid};
            std::optional<slop::RaycastHit2D> hit;
            if (const auto* circle = preview.try_get<slop::Circle2D>())
                hit = slop::CircleCast2D(it.world(), line.From, line.To, circle->Radius, filter);
            else if (const auto* box = preview.try_get<slop::Rectangle2D>())
                hit = slop::BoxCast2D(it.world(), line.From, line.To, box->Size, filter);
            else
                hit = slop::Raycast2D(it.world(), line.From, line.To, filter);

            if (hit)
                line.To.y = line.From.y - hit->Distance;
            preview.get_mut<slop::Transform>().Position = {line.To, 0};
        });
        world.system<>().kind<slop::phase::Physics2D>().run([&](flecs::iter& it) {
            const bool circle = input.GetKeyDown(slop::Key::Q);
            const bool box = !circle && input.GetKeyDown(slop::Key::E);
            auto& radius = area.get_mut<slop::Circle2D>().Radius;
            auto& size = area.get_mut<slop::Rectangle2D>().Size;
            if (!circle && !box && radius == 0 && size.x == 0)
                return;

            const auto center = glm::vec2(balls[0].get<slop::Transform>().Position);
            area.get_mut<slop::Transform>().Position = {center, 0};
            radius = circle ? 3.f : 0.f;
            size = box ? glm::vec2{7, 4} : glm::vec2{0};
            for (auto crate : boxes)
                crate.get_mut<slop::Rectangle2D>().BorderColor = box_border;

            std::vector<flecs::entity> matches;
            if (circle)
                matches = slop::OverlapCircle2D(it.world(), center, radius, {.Mask = solid});
            else if (box)
                matches = slop::OverlapBox2D(it.world(), center, size, {.Mask = solid});
            for (auto hit : matches) {
                if (hit.has<slop::Rectangle2D>() &&
                    hit.get<slop::RigidBody2D>().Type == slop::BodyType::DYNAMIC)
                    hit.get_mut<slop::Rectangle2D>().BorderColor = cyan;
            }
        });
        return app.Run({.Scene = scene, .MaxDeltaTime = .1f});
    } catch (const slop::log::FatalError&) {
        return 1;
    } catch (const std::exception& error) {
        slop::log::Error("{}", error.what());
        return 1;
    }
}
