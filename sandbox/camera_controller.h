#pragma once

#include "engine/camera/camera.h"

namespace slop {

class Input;

class CameraController {
public:
    CameraController(Camera& camera, Input& input);
    void Update(float delta_seconds);

private:
    void Reset();

    Camera& camera_;
    Input& input_;
    float yaw_ = 0.0f;
    float pitch_ = 0.0f;
};

} // namespace slop
