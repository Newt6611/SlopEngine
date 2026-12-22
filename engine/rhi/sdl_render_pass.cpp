#include "engine/rhi/sdl_render_pass.h"

#include "engine/rhi/sdl_graphics_pipeline.h"
#include "engine/rhi/sdl_index_buffer.h"
#include "engine/rhi/sdl_vertex_buffer.h"

#include "engine/rhi/sdl_resource.h"
#include "engine/rhi/sdl_sampler.h"
#include "engine/rhi/sdl_texture.h"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_gpu.h>
#include <array>
#include <stdexcept>
#include <string>

namespace slop {

SDLRenderPass::SDLRenderPass(SDLDevice& device, SDL_GPUCommandBuffer* command_buffer,
                             const SDL_GPUColorTargetInfo& color_target,
                             const SDL_GPUDepthStencilTargetInfo* depth_target, bool& pass_active,
                             float aspect_ratio)
    : device_(device),
      pass_(SDL_BeginGPURenderPass(command_buffer, &color_target, 1, depth_target)),
      pass_active_(pass_active), aspect_ratio_(aspect_ratio), has_depth_(depth_target != nullptr) {
    if (!pass_) {
        throw std::runtime_error(std::string("Render pass creation failed: ") + SDL_GetError());
    }
    pass_active_ = true;
}

SDLRenderPass::~SDLRenderPass() {
    SDL_EndGPURenderPass(pass_);
    pass_active_ = false;
}

void SDLRenderPass::bind_graphics_pipeline(const GraphicsPipeline& resource) {
    const auto& pipeline = sdl_resource<SDLGraphicsPipeline>(resource, device_);
    if (pipeline.has_depth() != has_depth_) {
        throw std::invalid_argument("Pipeline and render pass depth attachments must match");
    }
    SDL_BindGPUGraphicsPipeline(pass_, pipeline.get_native_pipeline());
    vertex_stride_ = pipeline.get_vertex_stride();
}

void SDLRenderPass::bind_vertex_buffer(const VertexBuffer& resource) {
    const auto& buffer = sdl_resource<SDLVertexBuffer>(resource, device_);
    SDL_GPUBufferBinding binding{};
    binding.buffer = buffer.get_native_buffer();
    SDL_BindGPUVertexBuffers(pass_, 0, &binding, 1);
    bound_vertex_bytes_ = buffer.get_size();
}

void SDLRenderPass::bind_index_buffer(const IndexBuffer& resource) {
    const auto& buffer = sdl_resource<SDLIndexBuffer>(resource, device_);
    SDL_GPUBufferBinding binding{};
    binding.buffer = buffer.get_native_buffer();
    SDL_BindGPUIndexBuffer(pass_, &binding, SDL_GPU_INDEXELEMENTSIZE_16BIT);
    bound_index_count_ = buffer.get_size() / sizeof(std::uint16_t);
}

void SDLRenderPass::bind_fragment_samplers(std::uint32_t first_slot,
                                           std::span<const TextureBinding> bindings) {
    if (bindings.empty()) {
        return;
    }

    // SDL GPU 3.2 supports 16 texture/sampler slots per shader stage.
    std::array<SDL_GPUTextureSamplerBinding, 16> native;
    if (first_slot >= native.size() || bindings.size() > native.size() - first_slot) {
        throw std::out_of_range("Fragment sampler bindings exceed SDL GPU's slot limit");
    }
    for (std::size_t i = 0; i < bindings.size(); ++i) {
        const auto& [texture, sampler] = bindings[i];
        if (texture.get_usage() != TextureUsage::SAMPLED) {
            throw std::invalid_argument("Fragment sampling requires a sampled texture");
        }
        native[i].texture = sdl_resource<SDLTexture>(texture, device_).get_native_texture();
        native[i].sampler = sdl_resource<SDLSampler>(sampler, device_).get_native_sampler();
    }
    SDL_BindGPUFragmentSamplers(pass_, first_slot, native.data(),
                                static_cast<Uint32>(bindings.size()));
}

void SDLRenderPass::draw(std::uint32_t vertex_count) {
    if (vertex_stride_ == 0) {
        throw std::logic_error("Bind a graphics pipeline before drawing");
    }
    if (vertex_count > bound_vertex_bytes_ / vertex_stride_) {
        throw std::logic_error("Draw requires more vertices than are bound");
    }
    SDL_DrawGPUPrimitives(pass_, vertex_count, 1, 0, 0);
}

void SDLRenderPass::draw_indexed(std::uint32_t index_count, std::uint32_t first_index,
                                 std::uint32_t vertex_offset) {
    if (vertex_stride_ == 0 || bound_vertex_bytes_ < vertex_stride_ || bound_index_count_ == 0) {
        throw std::logic_error("Bind a pipeline, vertex buffer and index buffer before drawing");
    }
    if (first_index > bound_index_count_ || index_count > bound_index_count_ - first_index) {
        throw std::logic_error("Draw requires more indices than are bound");
    }
    if (vertex_offset > INT32_MAX || vertex_offset >= bound_vertex_bytes_ / vertex_stride_) {
        throw std::logic_error("Vertex offset exceeds the bound vertex range");
    }
    SDL_DrawGPUIndexedPrimitives(pass_, index_count, 1, first_index,
                                 static_cast<Sint32>(vertex_offset), 0);
}

} // namespace slop
