#include "engine/rhi/sdl_render_pass.h"

#include "engine/rhi/sdl_graphics_pipeline.h"
#include "engine/rhi/sdl_index_buffer.h"
#include "engine/rhi/sdl_vertex_buffer.h"

#include "engine/rhi/sdl_resource.h"
#include "engine/rhi/sdl_sampler.h"
#include "engine/rhi/sdl_texture.h"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_gpu.h>
#include <string>

#include <stdexcept>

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

void SDLRenderPass::bind_fragment_sampler(std::uint32_t slot, const Texture& texture,
                                          const Sampler& sampler) {
    if (texture.get_usage() != TextureUsage::SAMPLED) {
        throw std::invalid_argument("Fragment sampling requires a sampled texture");
    }
    SDL_GPUTextureSamplerBinding binding{};
    binding.texture = sdl_resource<SDLTexture>(texture, device_).get_native_texture();
    binding.sampler = sdl_resource<SDLSampler>(sampler, device_).get_native_sampler();
    SDL_BindGPUFragmentSamplers(pass_, slot, &binding, 1);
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

void SDLRenderPass::draw_indexed(std::uint32_t index_count) {
    if (vertex_stride_ == 0 || bound_vertex_bytes_ < vertex_stride_ || bound_index_count_ == 0) {
        throw std::logic_error("Bind a pipeline, vertex buffer and index buffer before drawing");
    }
    if (index_count > bound_index_count_) {
        throw std::logic_error("Draw requires more indices than are bound");
    }
    SDL_DrawGPUIndexedPrimitives(pass_, index_count, 1, 0, 0, 0);
}

} // namespace slop
