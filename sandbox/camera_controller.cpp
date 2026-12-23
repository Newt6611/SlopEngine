#include "sandbox/camera_controller.h"

#include "engine/input/input.h"

#include <algorithm>

namespace slop {

CameraController::CameraController(Camera& camera, Input& input) : camera_(camera), input_(input) {
    Reset();
}

void CameraController::Reset() {
    yaw_ = 0.0f;
    pitch_ = glm::radians(-16.0f);
    camera_.SetPosition({0.0f, 0.8f, 3.15f});
    camera_.SetRotation(glm::angleAxis(pitch_, glm::vec3{1, 0, 0}));
}

void CameraController::Update(float delta_seconds) {
    const bool looking = input_.GetMouseButtonDown(MouseButton::RIGHT);
    const bool captured = input_.IsMouseCaptured();
    input_.SetMouseCapture(looking);

    if (input_.GetKeyDown(Key::R)) {
        Reset();
        return;
    }

    // Discard motion from before the right button captured the mouse.
    if (looking && captured) {
        constexpr float sensitivity = glm::radians(0.12f);
        constexpr float pitch_limit = glm::radians(89.0f);
        const auto delta = input_.GetMouseDelta();
        yaw_ -= delta.x * sensitivity;
        pitch_ = std::clamp(pitch_ - delta.y * sensitivity, -pitch_limit, pitch_limit);
        const auto yaw = glm::angleAxis(yaw_, glm::vec3{0, 1, 0});
        const auto pitch = glm::angleAxis(pitch_, glm::vec3{1, 0, 0});
        camera_.SetRotation(yaw * pitch);
    }

    const float right = input_.GetKeyDown(Key::D) - input_.GetKeyDown(Key::A);
    const float forward = input_.GetKeyDown(Key::W) - input_.GetKeyDown(Key::S);
    const float up = input_.GetKeyDown(Key::E) - input_.GetKeyDown(Key::Q);
    // Fly along the view direction, but keep vertical movement on world Y.
    auto direction = camera_.GetRotation() * glm::vec3{right, 0, -forward};
    direction.y += up;
    if (glm::length(direction) > 0.0f) {
        constexpr float speed = 3.0f;
        camera_.SetPosition(camera_.GetPosition() +
                            glm::normalize(direction) * speed * delta_seconds);
    }
}

} // namespace slop
