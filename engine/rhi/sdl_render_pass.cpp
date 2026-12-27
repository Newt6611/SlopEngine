#include "engine/rhi/sdl_render_pass.h"

#include "engine/core/logger.h"
#include "engine/rhi/sdl_graphics_pipeline.h"
#include "engine/rhi/sdl_index_buffer.h"
#include "engine/rhi/sdl_vertex_buffer.h"

#include "engine/rhi/sdl_resource.h"
#include "engine/rhi/sdl_sampler.h"
#include "engine/rhi/sdl_texture.h"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_gpu.h>
#include <array>

namespace slop {

SDLRenderPass::SDLRenderPass(SDLDevice& device, SDL_GPUCommandBuffer* command_buffer,
                             const SDL_GPUColorTargetInfo* color_target,
                             std::optional<TextureFormat> color_format,
                             const SDL_GPUDepthStencilTargetInfo* depth_target, bool& pass_active,
                             RenderStats& stats, float aspect_ratio)
    : device_(device), pass_(SDL_BeginGPURenderPass(command_buffer, color_target,
                                                    color_target ? 1u : 0u, depth_target)),
      pass_active_(pass_active), stats_(stats), aspect_ratio_(aspect_ratio),
      color_texture_(color_target ? color_target->texture : nullptr), color_format_(color_format),
      depth_texture_(depth_target ? depth_target->texture : nullptr) {
    if (!pass_) {
        log::Fatal("Render pass creation failed: {}", SDL_GetError());
    }
    pass_active_ = true;
    ++stats_.RenderPasses;
}

SDLRenderPass::~SDLRenderPass() {
    SDL_EndGPURenderPass(pass_);
    pass_active_ = false;
}

void SDLRenderPass::BindGraphicsPipeline(const GraphicsPipeline& resource) {
    const auto& pipeline = SDLResource<SDLGraphicsPipeline>(resource, device_);
    if (pipeline.HasColor() != (color_texture_ != nullptr) ||
        pipeline.GetColorFormat() != color_format_ ||
        pipeline.HasDepth() != (depth_texture_ != nullptr)) {
        log::Fatal("Pipeline and render pass attachments must match");
    }
    SDL_BindGPUGraphicsPipeline(pass_, pipeline.GetNativePipeline());
    vertex_stride_ = pipeline.GetVertexStride();
}

void SDLRenderPass::BindVertexBuffer(const VertexBuffer& resource) {
    const auto& buffer = SDLResource<SDLVertexBuffer>(resource, device_);
    SDL_GPUBufferBinding binding{};
    binding.buffer = buffer.GetNativeBuffer();
    SDL_BindGPUVertexBuffers(pass_, 0, &binding, 1);
    bound_vertex_bytes_ = buffer.GetSize();
}

void SDLRenderPass::BindIndexBuffer(const IndexBuffer& resource) {
    const auto& buffer = SDLResource<SDLIndexBuffer>(resource, device_);
    SDL_GPUBufferBinding binding{};
    binding.buffer = buffer.GetNativeBuffer();
    SDL_BindGPUIndexBuffer(pass_, &binding, SDL_GPU_INDEXELEMENTSIZE_16BIT);
    bound_index_count_ = buffer.GetSize() / sizeof(std::uint16_t);
}

void SDLRenderPass::BindFragmentSamplers(std::uint32_t first_slot,
                                         std::span<const TextureBinding> bindings) {
    if (bindings.empty()) {
        return;
    }

    // SDL GPU 3.2 supports 16 texture/sampler slots per shader stage.
    std::array<SDL_GPUTextureSamplerBinding, 16> native;
    if (first_slot >= native.size() || bindings.size() > native.size() - first_slot) {
        log::Fatal("Fragment sampler bindings exceed SDL GPU's slot limit");
    }
    for (std::size_t i = 0; i < bindings.size(); ++i) {
        const auto& [texture, sampler] = bindings[i];
        if (!HasUsage(texture.GetUsage(), TextureUsageFlags::SAMPLED)) {
            log::Fatal("Fragment sampling requires a sampled texture");
        }
        native[i].texture = SDLResource<SDLTexture>(texture, device_).GetNativeTexture();
        if (native[i].texture == depth_texture_ || native[i].texture == color_texture_) {
            log::Fatal("Cannot sample an active attachment in the same render pass");
        }
        native[i].sampler = SDLResource<SDLSampler>(sampler, device_).GetNativeSampler();
    }
    SDL_BindGPUFragmentSamplers(pass_, first_slot, native.data(),
                                static_cast<Uint32>(bindings.size()));
}

void SDLRenderPass::Draw(std::uint32_t vertex_count) {
    if (!vertex_stride_) {
        log::Error("Bind a graphics pipeline before drawing");
        return;
    }
    if (*vertex_stride_ && vertex_count > bound_vertex_bytes_ / *vertex_stride_) {
        log::Error("Draw requires more vertices than are bound");
        return;
    }
    SDL_DrawGPUPrimitives(pass_, vertex_count, 1, 0, 0);
    ++stats_.DrawCalls;
    stats_.Triangles += vertex_count / 3;
}

void SDLRenderPass::DrawIndexed(std::uint32_t index_count, std::uint32_t first_index,
                                std::uint32_t vertex_offset, std::uint32_t instance_count) {
    if (instance_count == 0) {
        return;
    }
    if (!vertex_stride_ || bound_vertex_bytes_ < *vertex_stride_ || bound_index_count_ == 0) {
        log::Error("Bind a pipeline, vertex buffer and index buffer before drawing");
        return;
    }
    if (first_index > bound_index_count_ || index_count > bound_index_count_ - first_index) {
        log::Error("Draw requires more indices than are bound");
        return;
    }
    if (vertex_offset > INT32_MAX ||
        (*vertex_stride_ && vertex_offset >= bound_vertex_bytes_ / *vertex_stride_)) {
        log::Error("Vertex offset exceeds the bound vertex range");
        return;
    }
    SDL_DrawGPUIndexedPrimitives(pass_, index_count, instance_count, first_index,
                                 static_cast<Sint32>(vertex_offset), 0);
    ++stats_.DrawCalls;
    ++stats_.IndexedDrawCalls;
    stats_.Triangles += static_cast<std::uint64_t>(index_count / 3) * instance_count;
}

} // namespace slop
