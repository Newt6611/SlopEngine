#pragma once

#include "engine/app/game_module.h"
#include "engine/ecs/pipeline.h"

#include <glm/vec2.hpp>

namespace slop {

class AssetManager;
class Canvas2D;

// The host owns the input device and assets. Both must outlive the runtime.
class GameRuntime final {
public:
    GameRuntime(Input& input, AssetManager& assets, GameModule game = {});

    GameRuntime(const GameRuntime&) = delete;
    GameRuntime& operator=(const GameRuntime&) = delete;

    [[nodiscard]] flecs::world& GetWorld() { return world_; }

    // The host updates input before this call and submits rendering afterwards.
    void RunFrame(float delta_time, glm::ivec2 drawable_size, Canvas2D* canvas = nullptr);

private:
    flecs::world world_;
};

} // namespace slop
