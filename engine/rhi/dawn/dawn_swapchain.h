#pragma once

#include "engine/rhi/swapchain.h"
#include "engine/rhi/texture.h"

#include <webgpu/webgpu_cpp.h>

#include <memory>

namespace slop {

class Window;

// The window and swapchain outlive any command buffer using their drawable.
class DawnSwapchain final : public Swapchain {
public:
    DawnSwapchain(Window& window, const wgpu::Instance& instance, const wgpu::Adapter& adapter,
                  const wgpu::Device& device);

    [[nodiscard]] wgpu::TextureFormat GetFormat() const { return config_.format; }
    [[nodiscard]] const wgpu::Device& GetDevice() const { return config_.device; }
    bool EncodesSRGB() const override {
        return config_.format == wgpu::TextureFormat::BGRA8UnormSrgb;
    }
    TextureSize Acquire(const wgpu::Device& device, wgpu::TextureView& view) const;
    void Present() const;
    void Discard() const;

private:
    Window& window_;
    // Destroy the surface before its backing view, including on initialization failure.
    std::shared_ptr<void> layer_;
    wgpu::Surface surface_;
    mutable wgpu::SurfaceConfiguration config_{};
    mutable bool acquired_ = false;
    mutable bool reconfigure_ = true;
};

} // namespace slop
