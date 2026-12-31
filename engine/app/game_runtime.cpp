#include "engine/app/game_runtime.h"

#include "engine/components/scene_3d.h"
#include "engine/modules/modules.h"
#include "engine/renderer/canvas_2d.h"

namespace slop {

GameRuntime::GameRuntime(Input& input, AssetManager& assets, GameModule game) {
    world_.import<CoreModule>();
    world_.emplace<InputState>(input);
    world_.emplace<AudioModule::Resources>(assets);
    if (game.RegisterComponents)
        game.RegisterComponents(world_);
    if (game.RegisterSystems)
        game.RegisterSystems(world_);
    if (game.OnStart)
        game.OnStart(world_);
}

void GameRuntime::RunFrame(float delta_time, glm::ivec2 drawable_size, Canvas2D* canvas) {
    if (auto* viewport = world_.try_get_mut<Viewport3D>())
        viewport->Size = drawable_size;
    if (canvas)
        canvas->Begin(drawable_size);
    slop::RunFrame(world_, delta_time);
}

} // namespace slop
