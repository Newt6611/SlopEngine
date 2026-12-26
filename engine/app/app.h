#pragma once

#include "engine/ecs/world.h"

#include <functional>
#include <limits>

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
    const Camera& View;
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
    void SetLightPreview(bool enabled) { preview_light_ = enabled; }
    int Run(const RunConfig& config);

private:
    struct BeginFrame;
    struct RenderSubmit;
    const RunConfig* active_ = nullptr;
    SDLWindow& window_;
    SDLInput& input_;
    AssetManager& assets_;
    Renderer& renderer_;
    bool preview_light_ = false;
    World world_;
};

} // namespace slop
