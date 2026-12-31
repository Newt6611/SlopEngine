#include "engine/app/app.h"

#include "engine/assets/asset_manager.h"
#include "engine/core/logger.h"
#include "engine/core/timer.h"
#include "engine/components/scene_3d.h"
#include "engine/input/sdl_input.h"
#include "engine/modules/modules.h"
#include "engine/renderer/canvas_2d.h"
#include "engine/renderer/renderer.h"
#include "engine/rhi/device.h"
#include "engine/window/sdl_window.h"

#include <algorithm>
#include <chrono>
#include <thread>

namespace slop {

void App::Submit(const RunConfig& config) {
    const auto& scene = config.Scene;
    const auto* view = config.View ? &config.View->get() : scene.View ? &*scene.View : nullptr;
    if (!view) {
        log::Fatal("App requires an active camera or an explicit view");
    }
    assets_.UploadPending();
    // A canvas used as the main scene must not be composited a second time.
    if (config.Canvas && &config.Scene != &config.Canvas->GetScene()) {
        renderer_.Render(scene, *view, *config.Canvas, scene.PreviewLight);
    } else {
        renderer_.Render(scene, *view, scene.PreviewLight);
    }
}

App::App(SDLWindow& window, SDLInput& input, AssetManager& assets, Renderer& renderer,
         GameModule game)
    : window_(window), input_(input), assets_(assets), renderer_(renderer) {
    world_.import<CoreModule>();
    world_.emplace<InputState>(input);
    world_.emplace<AudioModule::Resources>(assets);
    world_.system<>().kind<phase::BeginFrame>().immediate().run([this](flecs::iter& it) {
        GuardCallback(it, [&] {
            if (!active_)
                return;
            assets_.PollChanges(it.delta_time());
            input_.Update();
            if (auto* viewport = world_.try_get_mut<Viewport3D>())
                viewport->Size = window_.GetDrawableSize();
            if (active_->Canvas)
                active_->Canvas->Begin(window_.GetDrawableSize());
        });
    });
    if (game.RegisterComponents)
        game.RegisterComponents(world_);
    if (game.RegisterSystems)
        game.RegisterSystems(world_);
}

int App::Run(const RunConfig& config) {
    quit_requested_ = false;
    Timer timer;
    while (true) {
        window_.PollEvents();
        if (window_.ShouldClose()) {
            return 0;
        }
        renderer_.GetDevice().ProcessEvents();
        timer.Tick();
        active_ = &config;
        try {
            slop::RunFrame(world_, std::min(timer.GetDeltaTime(), config.MaxDeltaTime));
        } catch (...) {
            active_ = nullptr;
            throw;
        }
        active_ = nullptr;
        Submit(config);
        if (quit_requested_)
            return 0;
        // Avoid busy polling when a minimized window has no swapchain texture.
        std::this_thread::sleep_for(std::chrono::milliseconds(16));
    }
}

} // namespace slop
