#include "engine/rhi/dawn/dawn_device.h"

#include "engine/core/logger.h"
#include "engine/rhi/dawn/dawn_buffer.h"
#include "engine/rhi/dawn/dawn_graphics_pipeline.h"
#include "engine/rhi/dawn/dawn_swapchain.h"
#include "engine/rhi/dawn/dawn_texture.h"

#include <algorithm>
#include <cstring>
#include <utility>
#include <vector>

namespace slop {
namespace {

struct UniformStage {
    std::vector<wgpu::BindGroupEntry> Slots;
    bool Dirty = true;

    void Bind(const wgpu::Device& device, const wgpu::RenderPassEncoder& pass, std::uint32_t group,
              const DawnUniformLayout& layout) {
        if (!Dirty || !layout.Count)
            return;
        for (std::uint32_t i = 0; i < layout.Count; ++i) {
            if (i >= Slots.size() || !Slots[i].buffer)
                log::Fatal("Missing Dawn uniform at group {} slot {}", group, i);
        }
        wgpu::BindGroupDescriptor desc{};
        desc.layout = layout.Layout;
        desc.entryCount = layout.Count;
        desc.entries = Slots.data();
        pass.SetBindGroup(group, device.CreateBindGroup(&desc));
        Dirty = false;
    }
};

struct UniformState {
    UniformStage Vertex, Fragment;
};

struct RenderTargets {
    wgpu::TextureView Color, Depth;
    DawnTargetFormats Formats;
    TextureSize Size{};
};

wgpu::LoadOp ToDawnLoadOp(LoadOp op) {
    // WebGPU has no discard load op. Clearing is valid for unspecified contents.
    return op == LoadOp::LOAD ? wgpu::LoadOp::Load : wgpu::LoadOp::Clear;
}

wgpu::StoreOp ToDawnStoreOp(StoreOp op) {
    return op == StoreOp::STORE ? wgpu::StoreOp::Store : wgpu::StoreOp::Discard;
}

class DawnRenderPass final : public RenderPass {
public:
    DawnRenderPass(wgpu::RenderPassEncoder pass, const wgpu::Device& device, bool& active,
                   RenderTargets target, RenderStats& stats, UniformState& uniforms)
        : pass_(std::move(pass)), device_(device), active_(active), target_(std::move(target)),
          stats_(stats), uniforms_(uniforms) {
        active_ = true;
    }
    ~DawnRenderPass() override {
        pass_.End();
        active_ = false;
    }

    WGPURenderPassEncoder GetNativePass() const { return pass_.Get(); }

    float GetAspectRatio() const override {
        return static_cast<float>(target_.Size.Width) / target_.Size.Height;
    }
    void BindGraphicsPipeline(const GraphicsPipeline& resource) override {
        const auto* pipeline = dynamic_cast<const DawnGraphicsPipeline*>(&resource);
        if (!pipeline || pipeline->GetDevice().Get() != device_.Get() ||
            pipeline->GetFormats() != target_.Formats)
            log::Fatal("Dawn pipeline does not match the render pass");
        pass_.SetPipeline(pipeline->GetNativePipeline());
        stride_ = pipeline->GetVertexStride();
        vertex_layout_ = pipeline->GetVertexUniforms();
        fragment_layout_ = pipeline->GetFragmentUniforms();
        uniforms_.Vertex.Dirty = uniforms_.Fragment.Dirty = true;
        sampler_layout_ = pipeline->GetSamplerLayout();
        sampler_count_ = pipeline->GetSamplerCount();
        if (texture_count_ || pipeline->GetTextureCount())
            sampler_entries_.clear();
        texture_count_ = pipeline->GetTextureCount();
        // Auto-generated layouts belong to one pipeline. Keep the slots, not its bind group.
        sampler_entries_.resize(std::max(sampler_entries_.size(), std::size_t{2} * sampler_count_ + texture_count_));
        samplers_dirty_ = true;
    }
    void BindVertexBuffer(const Buffer& buffer) override {
        pass_.SetVertexBuffer(0, GetDawnBuffer(device_, buffer, BufferUsageFlags::VERTEX), 0,
                              buffer.GetSize());
        vertex_bytes_ = buffer.GetSize();
    }
    void BindIndexBuffer(const Buffer& buffer) override {
        pass_.SetIndexBuffer(GetDawnBuffer(device_, buffer, BufferUsageFlags::INDEX),
                             wgpu::IndexFormat::Uint16, 0, buffer.GetSize());
        index_count_ = buffer.GetSize() / sizeof(std::uint16_t);
    }
    void BindFragmentSamplers(std::uint32_t first,
                              std::span<const TextureBinding> bindings) override {
        if (bindings.empty())
            return;
        if (!sampler_layout_ || first >= sampler_count_ || bindings.size() > sampler_count_ - first)
            log::Fatal("Fragment sampler bindings exceed the Dawn pipeline layout");
        for (std::uint32_t i = 0; i < bindings.size(); ++i) {
            const auto* sampler = dynamic_cast<const DawnSampler*>(&bindings[i].Sampler);
            if (!sampler || sampler->GetDevice().Get() != device_.Get())
                log::Fatal("Expected a sampler belonging to this Dawn device");
            const auto index = 2 * (first + i);
            SetTexture(index, bindings[i].Texture);
            sampler_entries_[index + 1].binding = index + 1;
            sampler_entries_[index + 1].sampler = sampler->GetNativeSampler();
        }
        samplers_dirty_ = true;
    }
    void BindFragmentTexture(std::uint32_t slot, const Texture& texture) override {
        if (slot >= texture_count_)
            log::Fatal("Fragment texture exceeds the Dawn pipeline layout");
        SetTexture(2 * sampler_count_ + slot, texture);
        samplers_dirty_ = true;
    }
    void Draw(std::uint32_t count) override {
        if (!stride_ || (*stride_ && count > vertex_bytes_ / *stride_)) {
            log::Error("Draw requires a pipeline and enough bound vertices");
            return;
        }
        BindResources();
        pass_.Draw(count);
        ++stats_.DrawCalls;
        stats_.Triangles += count / 3;
    }
    void DrawIndexed(std::uint32_t count, std::uint32_t first, std::uint32_t offset,
                     std::uint32_t instances) override {
        if (!instances)
            return;
        if (!stride_ || !index_count_ || first > index_count_ || count > index_count_ - first ||
            offset > INT32_MAX || (*stride_ && offset >= vertex_bytes_ / *stride_)) {
            log::Error("DrawIndexed requires a pipeline and valid vertex and index ranges");
            return;
        }
        BindResources();
        pass_.DrawIndexed(count, instances, first, static_cast<std::int32_t>(offset));
        ++stats_.DrawCalls;
        ++stats_.IndexedDrawCalls;
        stats_.Triangles += std::uint64_t{count / 3} * instances;
    }

private:
    void SetTexture(std::uint32_t index, const Texture& resource) {
        const auto* texture = dynamic_cast<const DawnTexture*>(&resource);
        if (!texture || texture->GetDevice().Get() != device_.Get())
            log::Fatal("Expected a texture belonging to this Dawn device");
        if (!HasUsage(texture->GetUsage(), TextureUsageFlags::SAMPLED) ||
            texture->GetView().Get() == target_.Color.Get() ||
            texture->GetView().Get() == target_.Depth.Get())
            log::Fatal("Cannot sample a non-sampled texture or an active attachment");
        sampler_entries_[index].binding = index;
        sampler_entries_[index].textureView = texture->GetView();
    }

    void BindResources() {
        uniforms_.Vertex.Bind(device_, pass_, VertexUniformGroup, vertex_layout_);
        uniforms_.Fragment.Bind(device_, pass_, FragmentUniformGroup, fragment_layout_);
        if (!samplers_dirty_ || (!sampler_count_ && !texture_count_))
            return;
        for (std::uint32_t i = 0; i < sampler_count_; ++i) {
            if (!sampler_entries_[2 * i].textureView)
                log::Fatal("Missing Dawn fragment sampler at slot {}", i);
        }
        wgpu::BindGroupDescriptor desc{};
        desc.layout = sampler_layout_;
        for (std::uint32_t i = 0; i < texture_count_; ++i) {
            if (!sampler_entries_[2 * sampler_count_ + i].textureView)
                log::Fatal("Missing Dawn fragment texture at slot {}", i);
        }
        desc.entryCount = 2 * sampler_count_ + texture_count_;
        desc.entries = sampler_entries_.data();
        pass_.SetBindGroup(FragmentSamplerGroup, device_.CreateBindGroup(&desc));
        samplers_dirty_ = false;
    }

    wgpu::RenderPassEncoder pass_;
    const wgpu::Device& device_;
    bool& active_;
    RenderTargets target_;
    RenderStats& stats_;
    UniformState& uniforms_;
    DawnUniformLayout vertex_layout_, fragment_layout_;
    wgpu::BindGroupLayout sampler_layout_;
    std::vector<wgpu::BindGroupEntry> sampler_entries_;
    std::uint32_t sampler_count_ = 0, texture_count_ = 0;
    bool samplers_dirty_ = false;
    std::optional<std::uint32_t> stride_;
    std::uint32_t vertex_bytes_ = 0;
    std::uint32_t index_count_ = 0;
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
        if (!encoder_ || active_ || (!color && !depth))
            log::Fatal("Expected an idle Dawn encoder and at least one attachment");

        RenderTargets output{};
        wgpu::RenderPassDescriptor desc{};
        wgpu::RenderPassColorAttachment color_target{};
        if (color) {
            if (color->Texture) {
                const auto& texture = Attachment(*color->Texture, TextureUsageFlags::COLOR_TARGET);
                output.Color = texture.GetView();
                output.Formats.Color = texture.GetNativeTexture().GetFormat();
                output.Size = {texture.GetWidth(), texture.GetHeight()};
            } else {
                if (!swapchain_)
                    log::Fatal("Acquire a Dawn drawable before rendering to the swapchain");
                output.Color = view_;
                output.Formats.Color = swapchain_->GetFormat();
                output.Size = size_;
            }
            color_target.view = output.Color;
            color_target.loadOp = ToDawnLoadOp(color->LoadOp);
            color_target.storeOp = ToDawnStoreOp(color->StoreOp);
            const auto& c = color->ClearColor;
            color_target.clearValue = {c.R, c.G, c.B, c.A};
            desc.colorAttachmentCount = 1;
            desc.colorAttachments = &color_target;
        }
        wgpu::RenderPassDepthStencilAttachment depth_target{};
        if (depth) {
            const auto& texture =
                Attachment(depth->Texture, TextureUsageFlags::DEPTH_STENCIL_TARGET);
            if (color && (texture.GetWidth() != output.Size.Width ||
                          texture.GetHeight() != output.Size.Height))
                log::Fatal("Color and depth attachment sizes must match");
            output.Size = {texture.GetWidth(), texture.GetHeight()};
            output.Depth = texture.GetView();
            output.Formats.Depth = texture.GetNativeTexture().GetFormat();
            depth_target.view = output.Depth;
            depth_target.depthLoadOp = ToDawnLoadOp(depth->LoadOp);
            depth_target.depthStoreOp = ToDawnStoreOp(depth->StoreOp);
            depth_target.depthClearValue = depth->LoadOp == LoadOp::CLEAR ? depth->ClearDepth : 1.f;
            desc.depthStencilAttachment = &depth_target;
        }
        auto pass = encoder_.BeginRenderPass(&desc);
        if (!pass)
            log::Fatal("Cannot begin Dawn render pass");
        ++stats_.RenderPasses;
        return std::make_unique<DawnRenderPass>(std::move(pass), device_, active_,
                                                std::move(output), stats_, uniforms_);
    }

    void Submit() override {
        if (!encoder_ || active_)
            log::Fatal("Expected an unsubmitted Dawn command buffer with no active pass");
        if (page_)
            page_.Unmap();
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
        return BeginDawnCopyPass(device_, encoder_, active_);
    }
    void PushVertexUniformData(std::uint32_t slot, std::span<const std::byte> data) override {
        Push(uniforms_.Vertex, slot, data);
    }
    void PushFragmentUniformData(std::uint32_t slot, std::span<const std::byte> data) override {
        Push(uniforms_.Fragment, slot, data);
    }

private:
    const DawnTexture& Attachment(const Texture& resource, TextureUsage usage) const {
        const auto* texture = dynamic_cast<const DawnTexture*>(&resource);
        if (!texture || texture->GetDevice().Get() != device_.Get() ||
            !HasUsage(texture->GetUsage(), usage))
            log::Fatal("Expected a compatible attachment belonging to this Dawn device");
        return *texture;
    }

    void Push(UniformStage& stage, std::uint32_t slot, std::span<const std::byte> data) {
        if (!encoder_)
            log::Fatal("Dawn command buffer already submitted");
        if (!page_ && device_.GetLimits(&limits_) != wgpu::Status::Success)
            log::Fatal("Cannot query Dawn uniform limits");
        if (slot >= limits_.maxUniformBuffersPerShaderStage || data.empty() ||
            data.size() > limits_.maxUniformBufferBindingSize)
            log::Fatal("Invalid Dawn uniform slot or data size");

        // Keep earlier draws immutable. Recorded bind groups retain full pages.
        const auto size = (data.size() + 15) / 16 * 16;
        const auto alignment = limits_.minUniformBufferOffsetAlignment;
        auto offset = (used_ + alignment - 1) / alignment * alignment;
        if (!page_ || offset + size > page_.GetSize()) {
            if (page_)
                page_.Unmap();
            wgpu::BufferDescriptor desc{};
            desc.size = std::max<std::size_t>(65536, size);
            desc.usage = wgpu::BufferUsage::Uniform;
            desc.mappedAtCreation = true;
            page_ = device_.CreateBuffer(&desc);
            mapped_ = static_cast<std::byte*>(page_.GetMappedRange());
            if (!mapped_)
                log::Fatal("Cannot map Dawn uniform buffer");
            offset = 0;
        }
        std::memcpy(mapped_ + offset, data.data(), data.size());
        used_ = offset + size;
        if (stage.Slots.size() <= slot)
            stage.Slots.resize(slot + 1);
        auto& entry = stage.Slots[slot];
        entry.binding = slot;
        entry.buffer = page_;
        entry.offset = offset;
        entry.size = size;
        stage.Dirty = true;
    }

    UniformState uniforms_;
    wgpu::Limits limits_{};
    wgpu::Buffer page_;
    std::byte* mapped_ = nullptr;
    std::size_t used_ = 0;
    const wgpu::Device& device_;
    const wgpu::Queue& queue_;
    wgpu::CommandEncoder encoder_;
    const DawnSwapchain* swapchain_ = nullptr;
    wgpu::TextureView view_;
    TextureSize size_{};
    bool active_ = false;
};

} // namespace

WGPURenderPassEncoder GetDawnRenderPass(RenderPass& pass) {
    return dynamic_cast<DawnRenderPass&>(pass).GetNativePass();
}

std::unique_ptr<CommandBuffer> DawnDevice::CreateCommandBuffer() {
    return std::make_unique<DawnCommandBuffer>(device_, queue_);
}

} // namespace slop
