#pragma once

#include <glm/gtc/quaternion.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

namespace slop {

struct ActiveCamera {
    bool PreviewLight = false;
};

enum class ProjectionType { ORTHOGRAPHIC, PERSPECTIVE };

class Camera {
public:
    void SetPosition(const glm::vec3& position);
    void SetRotation(const glm::quat& rotation);
    void SetAspectRatio(float aspect_ratio);

    // Both projections use a right-handed view looking down -Z, with depth in [0, 1].
    void SetPerspective(float vertical_fov_radians, float near_plane, float far_plane);
    void SetOrthographic(float vertical_size, float near_plane, float far_plane);

    [[nodiscard]] const glm::vec3& GetPosition() const { return position_; }
    [[nodiscard]] const glm::quat& GetRotation() const { return rotation_; }
    [[nodiscard]] glm::vec3 GetForward() const { return rotation_ * glm::vec3{0.0f, 0.0f, -1.0f}; }
    [[nodiscard]] ProjectionType GetProjectionType() const { return projection_type_; }
    [[nodiscard]] glm::mat4 GetViewMatrix() const;
    [[nodiscard]] glm::mat4 GetProjectionMatrix() const;
    [[nodiscard]] glm::mat4 GetViewProjectionMatrix() const;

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
