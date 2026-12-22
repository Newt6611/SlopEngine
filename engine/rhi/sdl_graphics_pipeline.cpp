#include "engine/rhi/sdl_graphics_pipeline.h"

#include "engine/rhi/sdl_device.h"
#include "engine/rhi/sdl_shader.h"
#include "engine/rhi/sdl_swapchain.h"
#include "engine/rhi/sdl_texture_format.h"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_gpu.h>

#include <stdexcept>
#include <string>
#include <vector>

namespace slop {

SDLGraphicsPipeline::SDLGraphicsPipeline(SDLDevice& device, const SDLSwapchain& swapchain,
                                         const SDLShader& vertex_shader,
                                         const SDLShader& fragment_shader, VertexLayout layout,
                                         std::optional<TextureFormat> depth_format)
    : device_(device), vertex_stride_(layout.stride), has_depth_(depth_format.has_value()) {
    if (vertex_shader.get_stage() != ShaderStage::VERTEX ||
        fragment_shader.get_stage() != ShaderStage::FRAGMENT) {
        throw std::invalid_argument("Expected a vertex shader followed by a fragment shader");
    }

    SDL_GPUColorTargetDescription target{};
    target.format =
        SDL_GetGPUSwapchainTextureFormat(device.get_native_device(), swapchain.get_native_window());
    if (target.format == SDL_GPU_TEXTUREFORMAT_INVALID) {
        throw std::runtime_error(std::string("Cannot get swapchain format: ") + SDL_GetError());
    }

    if (layout.stride == 0 || layout.attributes.empty()) {
        throw std::invalid_argument("Expected a non-empty vertex layout");
    }

    SDL_GPUVertexBufferDescription binding{};
    binding.slot = 0;
    binding.pitch = layout.stride;
    binding.input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX;

    std::vector<SDL_GPUVertexAttribute> attributes;
    attributes.reserve(layout.attributes.size());
    for (const auto& attribute : layout.attributes) {
        const bool is_float2 = attribute.format == VertexFormat::FLOAT2;
        const auto width = (is_float2 ? 2 : 3) * sizeof(float);
        if (attribute.offset > layout.stride || width > layout.stride - attribute.offset) {
            throw std::invalid_argument("Vertex attribute exceeds the stride");
        }
        SDL_GPUVertexAttribute input{};
        input.location = attribute.location;
        input.buffer_slot = binding.slot;
        input.format =
            is_float2 ? SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2 : SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3;
        input.offset = attribute.offset;
        attributes.push_back(input);
    }

    SDL_GPUGraphicsPipelineCreateInfo info{};
    info.vertex_input_state.vertex_buffer_descriptions = &binding;
    info.vertex_input_state.num_vertex_buffers = 1;
    info.vertex_input_state.vertex_attributes = attributes.data();
    info.vertex_input_state.num_vertex_attributes = static_cast<Uint32>(attributes.size());
    info.vertex_shader = vertex_shader.get_native_shader();
    info.fragment_shader = fragment_shader.get_native_shader();
    info.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
    info.target_info.color_target_descriptions = &target;
    info.target_info.num_color_targets = 1;
    if (depth_format) {
        info.target_info.has_depth_stencil_target = true;
        if (depth_format != TextureFormat::DEPTH16_UNORM) {
            throw std::invalid_argument("Expected a depth format for the graphics pipeline");
        }
        info.target_info.depth_stencil_format = to_sdl_texture_format(*depth_format);
        info.depth_stencil_state.enable_depth_test = true;
        info.depth_stencil_state.enable_depth_write = true;
        info.depth_stencil_state.compare_op = SDL_GPU_COMPAREOP_LESS;
    }

    pipeline_ = SDL_CreateGPUGraphicsPipeline(device.get_native_device(), &info);
    if (!pipeline_) {
        throw std::runtime_error(std::string("Graphics pipeline creation failed: ") +
                                 SDL_GetError());
    }
}

SDLGraphicsPipeline::~SDLGraphicsPipeline() {
    SDL_ReleaseGPUGraphicsPipeline(device_.get_native_device(), pipeline_);
}

} // namespace slop
