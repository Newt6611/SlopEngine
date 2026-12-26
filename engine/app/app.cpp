#include "engine/app/app.h"

#include "engine/assets/asset_manager.h"
#include "engine/core/timer.h"
#include "engine/input/sdl_input.h"
#include "engine/renderer/canvas_2d.h"
#include "engine/renderer/renderer.h"
#include "engine/window/sdl_window.h"

#include <algorithm>
#include <chrono>
#include <thread>

namespace slop {

struct App::BeginFrame {
    App& Owner;

    flecs::system Register(flecs::world& ecs) {
        return ecs.system<>().kind<phase::BeginFrame>().immediate().run([this](flecs::iter& it) {
            detail::InvokeSystem(it, [&] {
                const auto* config = Owner.active_;
                if (!config) {
                    return;
                }
                Owner.input_.Update();
                if (config->Canvas) {
                    config->Canvas->Begin(Owner.window_.GetDrawableSize());
                }
                if (config->BeforeUpdate) {
                    config->BeforeUpdate(it.delta_time());
                }
            });
        });
    }
};

struct App::RenderSubmit {
    using Phase = phase::RenderSubmit;
    App& Owner;

    void Update(World&) {
        const auto* config = Owner.active_;
        if (!config) {
            return;
        }
        if (config->DrawOverlay) {
            config->DrawOverlay();
        }
        const auto& scene = config->Scene;
        const auto* view = config->View ? &config->View->get()
                           : scene.View ? &*scene.View
                                        : nullptr;
        if (!view) {
            log::Fatal("App requires an active camera or an explicit view");
        }
        Owner.assets_.UploadPending();
        // A canvas used as the main scene must not be composited a second time.
        if (config->Canvas && &config->Scene != &config->Canvas->GetScene()) {
            Owner.renderer_.Render(scene, *view, *config->Canvas, scene.PreviewLight);
        } else {
            Owner.renderer_.Render(scene, *view, scene.PreviewLight);
        }
    }
};

App::App(SDLWindow& window, SDLInput& input, AssetManager& assets, Renderer& renderer)
    : window_(window), input_(input), assets_(assets), renderer_(renderer) {
    world_.BindInput(input);
    world_.AddSystem<BeginFrame>(*this);
    world_.AddSystem<RenderSubmit>(*this);
}

int App::Run(const RunConfig& config) {
    quit_requested_ = false;
    Timer timer;
    while (true) {
        window_.PollEvents();
        if (window_.ShouldClose()) {
            return 0;
        }
        timer.Tick();
        active_ = &config;
        try {
            world_.Update(std::min(timer.GetDeltaTime(), config.MaxDeltaTime));
        } catch (...) {
            active_ = nullptr;
            throw;
        }
        active_ = nullptr;
        if (quit_requested_)
            return 0;
        // Avoid busy polling when a minimized window has no swapchain texture.
        std::this_thread::sleep_for(std::chrono::milliseconds(16));
    }
}

} // namespace slop
