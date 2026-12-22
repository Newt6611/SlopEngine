#include "engine/camera/camera.h"

#include "engine/core/logger.h"
#include <glm/ext/matrix_clip_space.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <cmath>
#include <numbers>

namespace slop {

void Camera::set_position(const glm::vec3& position) { position_ = position; }

void Camera::set_rotation(const glm::quat& rotation) {
    const float length = glm::length(rotation);
    if (!std::isfinite(length) || length == 0.0f) {
        log::warn("Camera rotation must be a finite, nonzero quaternion");
        return;
    }
    rotation_ = rotation / length;
}

void Camera::set_aspect_ratio(float aspect_ratio) {
    if (!std::isfinite(aspect_ratio) || aspect_ratio <= 0.0f) {
        log::warn("Camera aspect ratio must be positive and finite");
        return;
    }
    aspect_ratio_ = aspect_ratio;
}

void Camera::set_perspective(float vertical_fov_radians, float near_plane, float far_plane) {
    if (!(vertical_fov_radians > 0.0f && vertical_fov_radians < std::numbers::pi_v<float> &&
          near_plane > 0.0f && far_plane > near_plane && std::isfinite(far_plane))) {
        log::warn("Invalid perspective field of view or clipping planes");
        return;
    }
    projection_type_ = ProjectionType::PERSPECTIVE;
    vertical_fov_ = vertical_fov_radians;
    near_plane_ = near_plane;
    far_plane_ = far_plane;
}

void Camera::set_orthographic(float vertical_size, float near_plane, float far_plane) {
    if (!std::isfinite(vertical_size) || vertical_size <= 0.0f || !std::isfinite(near_plane) ||
        !std::isfinite(far_plane) || !(far_plane > near_plane)) {
        log::warn("Invalid orthographic size or clipping planes");
        return;
    }
    projection_type_ = ProjectionType::ORTHOGRAPHIC;
    vertical_size_ = vertical_size;
    near_plane_ = near_plane;
    far_plane_ = far_plane;
}

glm::mat4 Camera::get_view_matrix() const {
    const auto translation = glm::translate(glm::mat4{1.0f}, position_);
    return glm::inverse(translation * glm::mat4_cast(rotation_));
}

glm::mat4 Camera::get_projection_matrix() const {
    if (projection_type_ == ProjectionType::PERSPECTIVE) {
        return glm::perspectiveRH_ZO(vertical_fov_, aspect_ratio_, near_plane_, far_plane_);
    }

    const float half_height = vertical_size_ * 0.5f;
    const float half_width = half_height * aspect_ratio_;
    return glm::orthoRH_ZO(-half_width, half_width, -half_height, half_height, near_plane_,
                           far_plane_);
}

glm::mat4 Camera::get_view_projection_matrix() const {
    return get_projection_matrix() * get_view_matrix();
}

} // namespace slop
