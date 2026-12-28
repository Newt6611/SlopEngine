#include "engine/rhi/dawn/dawn_device.h"

#include "engine/core/logger.h"

#include <string_view>
#include <utility>

namespace slop {

DawnDevice::DawnDevice() {
    constexpr auto timed_wait = wgpu::InstanceFeatureName::TimedWaitAny;
    wgpu::InstanceDescriptor instance_desc{};
    instance_desc.requiredFeatureCount = 1;
    instance_desc.requiredFeatures = &timed_wait;
    instance_ = wgpu::CreateInstance(&instance_desc);
    if (!instance_)
        log::Fatal("Failed to create Dawn instance");

    wgpu::RequestAdapterOptions options{};
#ifdef __APPLE__
    options.backendType = wgpu::BackendType::Metal;
#endif
    // Keep the RHI factory synchronous. Never throw through a WebGPU callback.
    const auto adapter_request = instance_.RequestAdapter(
        &options, wgpu::CallbackMode::WaitAnyOnly,
        [this](wgpu::RequestAdapterStatus status, wgpu::Adapter adapter, wgpu::StringView message) {
            if (status == wgpu::RequestAdapterStatus::Success)
                adapter_ = std::move(adapter);
            else
                log::Error("Dawn adapter request failed: {}", std::string_view(message));
        });
    if (instance_.WaitAny(adapter_request, UINT64_MAX) != wgpu::WaitStatus::Success || !adapter_)
        log::Fatal("Failed to acquire a Dawn adapter");

    wgpu::Limits limits{};
    wgpu::SupportedFeatures features{};
    if (!adapter_.GetInfo(&info_) || !adapter_.GetLimits(&limits))
        log::Fatal("Failed to query Dawn adapter capabilities");
    adapter_.GetFeatures(&features);
    log::Info("Dawn adapter: {} ({}, {}), {} features, max 2D texture size {}",
              std::string_view(info_.device), GetDriverName(), std::string_view(info_.description),
              features.featureCount, limits.maxTextureDimension2D);

    wgpu::DeviceDescriptor desc{};
    desc.SetDeviceLostCallback(
        wgpu::CallbackMode::AllowSpontaneous,
        [](const wgpu::Device&, wgpu::DeviceLostReason reason, wgpu::StringView message) {
            if (reason != wgpu::DeviceLostReason::Destroyed &&
                reason != wgpu::DeviceLostReason::CallbackCancelled)
                log::Error("Dawn device lost: {}", std::string_view(message));
        });
    desc.SetUncapturedErrorCallback([](const wgpu::Device&, wgpu::ErrorType type,
                                       wgpu::StringView message) {
        log::Error("Dawn GPU error ({}): {}", std::to_underlying(type), std::string_view(message));
    });
    const auto device_request = adapter_.RequestDevice(
        &desc, wgpu::CallbackMode::WaitAnyOnly,
        [this](wgpu::RequestDeviceStatus status, wgpu::Device device, wgpu::StringView message) {
            if (status == wgpu::RequestDeviceStatus::Success)
                device_ = std::move(device);
            else
                log::Error("Dawn device request failed: {}", std::string_view(message));
        });
    if (instance_.WaitAny(device_request, UINT64_MAX) != wgpu::WaitStatus::Success || !device_)
        log::Fatal("Failed to create Dawn device");
    queue_ = device_.GetQueue();
    if (!queue_)
        log::Fatal("Failed to acquire Dawn queue");
}

const char* DawnDevice::GetDriverName() const {
    switch (info_.backendType) {
    case wgpu::BackendType::Metal:
        return "metal";
    case wgpu::BackendType::Vulkan:
        return "vulkan";
    case wgpu::BackendType::D3D12:
        return "direct3d12";
    case wgpu::BackendType::D3D11:
        return "direct3d11";
    case wgpu::BackendType::OpenGL:
        return "opengl";
    case wgpu::BackendType::OpenGLES:
        return "opengles";
    default:
        return "unknown";
    }
}

bool DawnDevice::SupportsShaderFormat(ShaderFormat) const { return false; }

std::unique_ptr<Swapchain> DawnDevice::CreateSwapchain(Window&) {
    log::Fatal("Dawn swapchains are not implemented yet");
}
std::unique_ptr<Sampler> DawnDevice::CreateSampler(SamplerDesc) {
    log::Fatal("Dawn samplers are not implemented yet");
}
std::unique_ptr<Texture> DawnDevice::CreateTexture(TextureDesc) {
    log::Fatal("Dawn textures are not implemented yet");
}
std::unique_ptr<VertexBuffer> DawnDevice::CreateVertexBuffer(std::uint32_t) {
    log::Fatal("Dawn vertex buffers are not implemented yet");
}
std::unique_ptr<IndexBuffer> DawnDevice::CreateIndexBuffer(std::uint32_t) {
    log::Fatal("Dawn index buffers are not implemented yet");
}
std::unique_ptr<TransferBuffer> DawnDevice::CreateTransferBuffer(std::uint32_t) {
    log::Fatal("Dawn transfer buffers are not implemented yet");
}
std::unique_ptr<Shader> DawnDevice::CreateShader(ShaderStage, ShaderFormat,
                                                 std::span<const std::uint8_t>, const char*,
                                                 ShaderResources) {
    log::Fatal("Dawn shaders are not implemented yet");
}
std::unique_ptr<GraphicsPipeline> DawnDevice::CreateGraphicsPipeline(const Swapchain*,
                                                                     const Shader&, const Shader&,
                                                                     VertexLayout,
                                                                     GraphicsPipelineState) {
    log::Fatal("Dawn graphics pipelines are not implemented yet");
}
std::unique_ptr<CommandBuffer> DawnDevice::CreateCommandBuffer() {
    log::Fatal("Dawn command buffers are not implemented yet");
}

} // namespace slop
