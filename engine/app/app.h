#pragma once

#include "engine/ecs/world.h"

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
    std::function<void(float)> BeforeUpdate{};
    std::function<void()> DrawOverlay{};
};

class App final {
public:
    // The window, input, assets and renderer must outlive the app.
    App(SDLWindow& window, SDLInput& input, AssetManager& assets, Renderer& renderer);

    [[nodiscard]] World& GetWorld() { return world_; }
    int Run(const RunConfig& config);
    // A menu or system can request exit after the current frame is submitted.
    void RequestQuit() { quit_requested_ = true; }

private:
    struct BeginFrame;
    struct RenderSubmit;
    bool quit_requested_ = false;
    const RunConfig* active_ = nullptr;
    SDLWindow& window_;
    SDLInput& input_;
    AssetManager& assets_;
    Renderer& renderer_;
    World world_;
};

} // namespace slop
