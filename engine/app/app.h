#pragma once

#include <flecs.h>

#include "engine/app/game_module.h"
#include "engine/ecs/pipeline.h"

#include <functional>
#include <limits>
#include <optional>

namespace slop {

class AssetManager;
class Camera;
class Canvas2D;
class Renderer;
struct RenderScene;
class SDLInput;
class SDLWindow;

struct RunConfig {
    const RenderScene& Scene;
    std::optional<std::reference_wrapper<const Camera>> View{};
    Canvas2D* Canvas = nullptr;
    float MaxDeltaTime = std::numeric_limits<float>::max();
};

class App final {
public:
    // The window, input, assets and renderer must outlive the app.
    App(SDLWindow& window, SDLInput& input, AssetManager& assets, Renderer& renderer,
        GameModule game = {});

    App(const App&) = delete;
    App& operator=(const App&) = delete;

    [[nodiscard]] flecs::world& GetWorld() { return world_; }
    int Run(const RunConfig& config);
    // A menu or system can request exit after the current frame is submitted.
    void RequestQuit() { quit_requested_ = true; }

private:
    void Submit(const RunConfig& config);
    bool quit_requested_ = false;
    const RunConfig* active_ = nullptr;
    SDLWindow& window_;
    SDLInput& input_;
    AssetManager& assets_;
    Renderer& renderer_;
    flecs::world world_;
};

} // namespace slop
