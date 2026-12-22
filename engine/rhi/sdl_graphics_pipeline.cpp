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
namespace {

SDL_GPUCompareOp to_sdl_compare_op(CompareOp value) {
    switch (value) {
    case CompareOp::NEVER:
        return SDL_GPU_COMPAREOP_NEVER;
    case CompareOp::LESS:
        return SDL_GPU_COMPAREOP_LESS;
    case CompareOp::EQUAL:
        return SDL_GPU_COMPAREOP_EQUAL;
    case CompareOp::LESS_OR_EQUAL:
        return SDL_GPU_COMPAREOP_LESS_OR_EQUAL;
    case CompareOp::GREATER:
        return SDL_GPU_COMPAREOP_GREATER;
    case CompareOp::NOT_EQUAL:
        return SDL_GPU_COMPAREOP_NOT_EQUAL;
    case CompareOp::GREATER_OR_EQUAL:
        return SDL_GPU_COMPAREOP_GREATER_OR_EQUAL;
    case CompareOp::ALWAYS:
        return SDL_GPU_COMPAREOP_ALWAYS;
    }
    throw std::invalid_argument("Unknown compare op");
}

SDL_GPUCullMode to_sdl_cull_mode(CullMode value) {
    switch (value) {
    case CullMode::NONE:
        return SDL_GPU_CULLMODE_NONE;
    case CullMode::FRONT:
        return SDL_GPU_CULLMODE_FRONT;
    case CullMode::BACK:
        return SDL_GPU_CULLMODE_BACK;
    }
    throw std::invalid_argument("Unknown cull mode");
}

SDL_GPUFillMode to_sdl_fill_mode(FillMode value) {
    switch (value) {
    case FillMode::FILL:
        return SDL_GPU_FILLMODE_FILL;
    case FillMode::LINE:
        return SDL_GPU_FILLMODE_LINE;
    }
    throw std::invalid_argument("Unknown fill mode");
}

} // namespace

SDLGraphicsPipeline::SDLGraphicsPipeline(SDLDevice& device, const SDLSwapchain& swapchain,
                                         const SDLShader& vertex_shader,
                                         const SDLShader& fragment_shader, VertexLayout layout,
                                         GraphicsPipelineState state)
    : device_(device), vertex_stride_(layout.stride), has_depth_(state.depth.has_value()) {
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
    info.rasterizer_state.cull_mode = to_sdl_cull_mode(state.cull_mode);
    info.rasterizer_state.fill_mode = to_sdl_fill_mode(state.fill_mode);
    info.rasterizer_state.front_face = SDL_GPU_FRONTFACE_COUNTER_CLOCKWISE;
    if (state.depth) {
        const auto& depth = *state.depth;
        info.target_info.has_depth_stencil_target = true;
        if (depth.format != TextureFormat::DEPTH16_UNORM) {
            throw std::invalid_argument("Expected a depth format for the graphics pipeline");
        }
        info.target_info.depth_stencil_format = to_sdl_texture_format(depth.format);
        info.depth_stencil_state.enable_depth_test = depth.enable_test;
        info.depth_stencil_state.enable_depth_write = depth.enable_write;
        info.depth_stencil_state.compare_op = to_sdl_compare_op(depth.compare_op);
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
