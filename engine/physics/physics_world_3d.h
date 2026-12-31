#pragma once

#include <glm/vec3.hpp>

#include <memory>

namespace flecs {
struct world;
}

namespace slop {

class PhysicsWorld3D final {
public:
    PhysicsWorld3D();
    ~PhysicsWorld3D();

    PhysicsWorld3D(const PhysicsWorld3D&) = delete;
    PhysicsWorld3D& operator=(const PhysicsWorld3D&) = delete;

    [[nodiscard]] glm::vec3 GetGravity() const;
    void SetGravity(glm::vec3 gravity);

private:
    friend struct PhysicsBody3D;
    friend class PhysicsSystem3D;
    void Prepare(float delta_seconds);
    [[nodiscard]] float SimulationTime() const;
    static void RegisterCharacters(flecs::world& world);
    void Simulate(flecs::world world);
    void DispatchContacts(flecs::world world);

    struct State;
    std::unique_ptr<State> state_;
};

} // namespace slop
