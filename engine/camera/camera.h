#pragma once

#include <glm/gtc/quaternion.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

namespace slop {

enum class ProjectionType { ORTHOGRAPHIC, PERSPECTIVE };

class Camera {
public:
    void set_position(const glm::vec3& position);
    void set_rotation(const glm::quat& rotation);
    void set_aspect_ratio(float aspect_ratio);

    // Both projections use a right-handed view looking down -Z, with depth in [0, 1].
    void set_perspective(float vertical_fov_radians, float near_plane, float far_plane);
    void set_orthographic(float vertical_size, float near_plane, float far_plane);

    [[nodiscard]] const glm::vec3& get_position() const { return position_; }
    [[nodiscard]] const glm::quat& get_rotation() const { return rotation_; }
    [[nodiscard]] ProjectionType get_projection_type() const { return projection_type_; }
    [[nodiscard]] glm::mat4 get_view_matrix() const;
    [[nodiscard]] glm::mat4 get_projection_matrix() const;
    [[nodiscard]] glm::mat4 get_view_projection_matrix() const;

private:
    glm::vec3 position_{0.0f};
    glm::quat rotation_{1.0f, 0.0f, 0.0f, 0.0f};
    ProjectionType projection_type_ = ProjectionType::PERSPECTIVE;
    float vertical_fov_ = glm::radians(60.0f);
    float vertical_size_ = 2.0f;
    float aspect_ratio_ = 1.0f;
    float near_plane_ = 0.1f;
    float far_plane_ = 100.0f;
};

} // namespace slop
