#include "engine/systems/fly_camera_system.h"

#include "engine/camera/camera.h"
#include "engine/components/fly_camera_controller.h"
#include "engine/components/transform.h"
#include "engine/core/logger.h"
#include "engine/ecs/pipeline.h"
#include "engine/input/input.h"

#include <algorithm>
#include <cmath>

namespace slop {

void FlyCameraSystem::Update(flecs::world& world, float delta_time) {
    world.query_builder<ActiveCamera, const Camera, Transform, FlyCameraController>().each(
        [&](ActiveCamera& active, const Camera&, Transform& pose, FlyCameraController& fly) {
            const auto* state = world.try_get<InputState>();
            if (!state)
                log::Fatal("No input device bound to this world");
            auto& input = state->Device;
            if (!fly.initial_) {
                fly.initial_ = FlyCameraController::Pose{pose.Position, pose.Rotation};
            }
            active.PreviewLight = fly.EnableLightPreview && input.GetKeyDown(Key::L);
            const bool looking =
                !active.PreviewLight && input.GetMouseButtonDown(MouseButton::RIGHT);
            const bool captured = input.IsMouseCaptured();
            input.SetMouseCapture(looking);
            if (active.PreviewLight) {
                return;
            }
            if (input.GetKeyDown(Key::R)) {
                pose.Position = fly.initial_->Position;
                pose.Rotation = fly.initial_->Rotation;
                return;
            }

            // Discard motion from before the right button captured the mouse.
            if (looking && captured) {
                constexpr float limit = glm::radians(89.0f);
                const auto delta = input.GetMouseDelta() * fly.Sensitivity;
                const auto forward = pose.Rotation * glm::vec3{0, 0, -1};
                const float yaw = std::atan2(-forward.x, -forward.z) - delta.x;
                const float pitch = std::clamp(
                    std::asin(std::clamp(forward.y, -1.0f, 1.0f)) - delta.y, -limit, limit);
                pose.Rotation = glm::angleAxis(yaw, glm::vec3{0, 1, 0}) *
                                glm::angleAxis(pitch, glm::vec3{1, 0, 0});
            }

            const float right = input.GetKeyDown(Key::D) - input.GetKeyDown(Key::A);
            const float forward = input.GetKeyDown(Key::W) - input.GetKeyDown(Key::S);
            auto direction = pose.Rotation * glm::vec3{right, 0, -forward};
            direction.y += input.GetKeyDown(Key::E) - input.GetKeyDown(Key::Q);
            if (glm::length(direction) > 0.0f) {
                pose.Position += glm::normalize(direction) * fly.Speed * delta_time;
            }
        });
}

} // namespace slop
