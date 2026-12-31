#include "engine/rhi/dawn/dawn_swapchain.h"

#include "engine/core/logger.h"
#include "engine/rhi/dawn/dawn_device.h"
#include "engine/window/window.h"

#include <algorithm>
#include <span>

namespace slop {

std::unique_ptr<Swapchain> DawnDevice::CreateSwapchain(Window& window) {
    return std::make_unique<DawnSwapchain>(window, instance_, adapter_, device_);
}

DawnSwapchain::DawnSwapchain(Window& window, const wgpu::Instance& instance,
                             const wgpu::Adapter& adapter, const wgpu::Device& device)
    : window_(window) {
#ifdef _WIN32
    const auto native = window.GetWin32Surface();
    if (!native.Handle || !native.Instance)
        log::Fatal("Cannot obtain Win32 window handles for Dawn");
    wgpu::SurfaceSourceWindowsHWND source{};
    source.hinstance = native.Instance;
    source.hwnd = native.Handle;
#else
    layer_ = window.CreateMetalLayer();
    if (!layer_)
        log::Fatal("Dawn swapchains currently require a window with Metal layer support");
    wgpu::SurfaceSourceMetalLayer source{};
    source.layer = layer_.get();
#endif
    wgpu::SurfaceDescriptor desc{};
    desc.nextInChain = &source;
    surface_ = instance.CreateSurface(&desc);
    wgpu::SurfaceCapabilities caps{};
    if (!surface_ || surface_.GetCapabilities(adapter, &caps) != wgpu::Status::Success || !caps.formatCount)
        log::Fatal("Cannot query Dawn surface formats");

    const std::span formats(caps.formats, caps.formatCount);
    constexpr auto srgb = wgpu::TextureFormat::BGRA8UnormSrgb;
    config_.device = device;
    config_.format = std::ranges::find(formats, srgb) != formats.end() ? srgb : formats.front();
    config_.presentMode = wgpu::PresentMode::Fifo;
}

TextureSize DawnSwapchain::Acquire(const wgpu::Device& device, wgpu::TextureView& view) const {
    if (device.Get() != config_.device.Get() || acquired_)
        log::Fatal("Expected an available swapchain belonging to this Dawn device");

    if (window_.IsMinimized())
        return {};
    const auto pixels = window_.GetDrawableSize();
    if (pixels.x <= 0 || pixels.y <= 0)
        return {};
    const auto width = static_cast<std::uint32_t>(pixels.x);
    const auto height = static_cast<std::uint32_t>(pixels.y);
    if (reconfigure_ || config_.width != width || config_.height != height) {
        config_.width = width;
        config_.height = height;
        surface_.Configure(&config_);
        reconfigure_ = false;
    }

    wgpu::SurfaceTexture frame{};
    surface_.GetCurrentTexture(&frame);
    using Status = wgpu::SurfaceGetCurrentTextureStatus;
    switch (frame.status) {
    case Status::SuccessOptimal:
        break;
    case Status::SuccessSuboptimal:
        reconfigure_ = true;
        break;
    case Status::Outdated:
        reconfigure_ = true;
        return {};
    case Status::Timeout:
        return {};
    case Status::Lost:
        log::Fatal("Dawn surface lost");
    case Status::Error:
        log::Fatal("Dawn surface acquisition failed");
    }
    if (!frame.texture)
        log::Fatal("Dawn returned an empty surface texture");
    view = frame.texture.CreateView();
    acquired_ = true;
    return {width, height};
}

void DawnSwapchain::Present() const {
    acquired_ = false;
    if (surface_.Present() != wgpu::Status::Success)
        log::Fatal("Dawn presentation failed");
}

void DawnSwapchain::Discard() const {
    // Release the unpresented texture when recording is abandoned.
    surface_.Unconfigure();
    acquired_ = false;
    reconfigure_ = true;
}

} // namespace slop
