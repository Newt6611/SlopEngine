#include "engine/rhi/dawn/dawn_device.h"

#include "engine/core/logger.h"
#include "engine/rhi/dawn/dawn_graphics_pipeline.h"
#include "engine/rhi/dawn/dawn_swapchain.h"

#include <utility>

namespace slop {
namespace {

class DawnRenderPass final : public RenderPass {
public:
    DawnRenderPass(wgpu::RenderPassEncoder pass, TextureSize size, bool& active,
                   const DawnSwapchain& target, RenderStats& stats)
        : pass_(std::move(pass)), size_(size), active_(active), target_(target), stats_(stats) {
        active_ = true;
    }
    ~DawnRenderPass() override {
        pass_.End();
        active_ = false;
    }

    float GetAspectRatio() const override { return static_cast<float>(size_.Width) / size_.Height; }
    void BindGraphicsPipeline(const GraphicsPipeline& resource) override {
        const auto* pipeline = dynamic_cast<const DawnGraphicsPipeline*>(&resource);
        if (!pipeline || pipeline->GetDevice().Get() != target_.GetDevice().Get() ||
            pipeline->GetFormat() != target_.GetFormat())
            log::Fatal("Dawn pipeline does not match the render pass");
        pass_.SetPipeline(pipeline->GetNativePipeline());
        bound_ = true;
    }
    void BindVertexBuffer(const VertexBuffer&) override { Unsupported(); }
    void BindIndexBuffer(const IndexBuffer&) override { Unsupported(); }
    void BindFragmentSamplers(std::uint32_t, std::span<const TextureBinding>) override {
        Unsupported();
    }
    void Draw(std::uint32_t count) override {
        if (!bound_) {
            log::Error("Bind a graphics pipeline before drawing");
            return;
        }
        pass_.Draw(count);
        ++stats_.DrawCalls;
        stats_.Triangles += count / 3;
    }
    void DrawIndexed(std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t) override {
        Unsupported();
    }

private:
    [[noreturn]] static void Unsupported() {
        log::Fatal("Dawn vertex, index and sampler bindings are not implemented yet");
    }
    wgpu::RenderPassEncoder pass_;
    TextureSize size_;
    bool& active_;
    const DawnSwapchain& target_;
    RenderStats& stats_;
    bool bound_ = false;
};

class DawnCommandBuffer final : public CommandBuffer {
public:
    DawnCommandBuffer(const wgpu::Device& device, const wgpu::Queue& queue)
        : device_(device), queue_(queue), encoder_(device.CreateCommandEncoder()) {
        if (!encoder_)
            log::Fatal("Cannot create Dawn command encoder");
    }

    ~DawnCommandBuffer() override {
        if (swapchain_)
            swapchain_->Discard();
    }

    TextureSize AcquireSwapchainTexture(const Swapchain& swapchain) override {
        if (!encoder_ || active_ || swapchain_)
            log::Fatal("Expected a fresh Dawn command buffer for swapchain acquisition");
        const auto* target = dynamic_cast<const DawnSwapchain*>(&swapchain);
        if (!target)
            log::Fatal("Expected a Dawn swapchain");
        size_ = target->Acquire(device_, view_);
        if (view_)
            swapchain_ = target;
        return size_;
    }

    std::unique_ptr<RenderPass> BeginRenderPass(std::optional<ColorAttachment> color,
                                                std::optional<DepthAttachment> depth) override {
        if (!encoder_ || active_ || !swapchain_)
            log::Fatal("Acquire a Dawn drawable and end the previous pass before rendering");
        if (!color || color->Texture || depth)
            log::Fatal("Dawn currently requires a single swapchain color attachment");

        wgpu::RenderPassColorAttachment target{};
        target.view = view_;
        // WebGPU has no discard load op. Clearing is valid for unspecified contents.
        target.loadOp = color->LoadOp == LoadOp::LOAD ? wgpu::LoadOp::Load : wgpu::LoadOp::Clear;
        target.storeOp =
            color->StoreOp == StoreOp::STORE ? wgpu::StoreOp::Store : wgpu::StoreOp::Discard;
        const auto& c = color->ClearColor;
        target.clearValue = {c.R, c.G, c.B, c.A};
        wgpu::RenderPassDescriptor desc{};
        desc.colorAttachmentCount = 1;
        desc.colorAttachments = &target;
        auto pass = encoder_.BeginRenderPass(&desc);
        if (!pass)
            log::Fatal("Cannot begin Dawn render pass");
        ++stats_.RenderPasses;
        return std::make_unique<DawnRenderPass>(std::move(pass), size_, active_, *swapchain_,
                                                stats_);
    }

    void Submit() override {
        if (!encoder_ || active_)
            log::Fatal("Expected an unsubmitted Dawn command buffer with no active pass");
        auto commands = encoder_.Finish();
        encoder_ = nullptr;
        if (!commands)
            log::Fatal("Cannot finish Dawn command buffer");
        queue_.Submit(1, &commands);
        view_ = nullptr;
        if (auto* target = std::exchange(swapchain_, nullptr))
            target->Present();
    }

    std::unique_ptr<CopyPass> BeginCopyPass() override {
        log::Fatal("Dawn copy passes are not implemented yet");
    }
    void PushVertexUniformData(std::uint32_t, std::span<const std::byte>) override {
        log::Fatal("Dawn vertex uniforms are not implemented yet");
    }
    void PushFragmentUniformData(std::uint32_t, std::span<const std::byte>) override {
        log::Fatal("Dawn fragment uniforms are not implemented yet");
    }

private:
    const wgpu::Device& device_;
    const wgpu::Queue& queue_;
    wgpu::CommandEncoder encoder_;
    const DawnSwapchain* swapchain_ = nullptr;
    wgpu::TextureView view_;
    TextureSize size_{};
    bool active_ = false;
};

} // namespace

std::unique_ptr<CommandBuffer> DawnDevice::CreateCommandBuffer() {
    return std::make_unique<DawnCommandBuffer>(device_, queue_);
}

} // namespace slop
