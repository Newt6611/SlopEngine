#pragma once

namespace slop {

class World;

class System {
public:
    System() = default;
    virtual ~System() = default;

    System(const System&) = delete;
    System& operator=(const System&) = delete;

protected:
    [[nodiscard]] World& GetWorld() const;

    virtual void OnStart() {}
    virtual void OnUpdate(float /*delta_time*/) {}
    virtual void OnDestroy() {}

private:
    friend class World;

    World* world_ = nullptr;
};

} // namespace slop
