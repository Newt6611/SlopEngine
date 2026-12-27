#include "engine/rhi/sdl_graphics_pipeline.h"

#include "engine/core/logger.h"
#include "engine/rhi/sdl_device.h"
#include "engine/rhi/sdl_shader.h"
#include "engine/rhi/sdl_swapchain.h"
#include "engine/rhi/sdl_texture_format.h"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_gpu.h>

#include <vector>

namespace slop {
namespace {

SDL_GPUCompareOp ToSDLCompareOp(CompareOp value) {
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
    log::Fatal("Unknown compare op");
}

SDL_GPUCullMode ToSDLCullMode(CullMode value) {
    switch (value) {
    case CullMode::NONE:
        return SDL_GPU_CULLMODE_NONE;
    case CullMode::FRONT:
        return SDL_GPU_CULLMODE_FRONT;
    case CullMode::BACK:
        return SDL_GPU_CULLMODE_BACK;
    }
    log::Fatal("Unknown cull mode");
}

SDL_GPUFillMode ToSDLFillMode(FillMode value) {
    switch (value) {
    case FillMode::FILL:
        return SDL_GPU_FILLMODE_FILL;
    case FillMode::LINE:
        return SDL_GPU_FILLMODE_LINE;
    }
    log::Fatal("Unknown fill mode");
}

} // namespace

SDLGraphicsPipeline::SDLGraphicsPipeline(SDLDevice& device, const SDLSwapchain* swapchain,
                                         const SDLShader& vertex_shader,
                                         const SDLShader& fragment_shader, VertexLayout layout,
                                         GraphicsPipelineState state)
    : device_(device), vertex_stride_(layout.Stride), has_color_(swapchain || state.ColorFormat),
      color_format_(state.ColorFormat), has_depth_(state.Depth.has_value()) {
    if (vertex_shader.GetStage() != ShaderStage::VERTEX ||
        fragment_shader.GetStage() != ShaderStage::FRAGMENT) {
        log::Fatal("Expected a vertex shader followed by a fragment shader");
    }

    SDL_GPUColorTargetDescription target{};
    if (state.ColorFormat) {
        if (swapchain || !IsColorFormat(*state.ColorFormat)) {
            log::Fatal("Offscreen color requires an RGBA format and no swapchain");
        }
        target.format = ToSDLTextureFormat(*state.ColorFormat);
    } else if (swapchain) {
        target.format = SDL_GetGPUSwapchainTextureFormat(device.GetNativeDevice(),
                                                         swapchain->GetNativeWindow());
        if (target.format == SDL_GPU_TEXTUREFORMAT_INVALID) {
            log::Fatal("Cannot get swapchain format: {}", SDL_GetError());
        }
    }
    if (has_color_) {
        if (state.BlendMode != BlendMode::OPAQUE) {
            const bool additive = state.BlendMode == BlendMode::ADDITIVE;
            auto& blend = target.blend_state;
            blend.enable_blend = true;
            blend.color_blend_op = SDL_GPU_BLENDOP_ADD;
            blend.src_color_blendfactor = SDL_GPU_BLENDFACTOR_SRC_ALPHA;
            blend.dst_color_blendfactor =
                additive ? SDL_GPU_BLENDFACTOR_ONE : SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
            // Adding light changes RGB without changing the surface coverage.
            blend.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
            blend.src_alpha_blendfactor =
                additive ? SDL_GPU_BLENDFACTOR_ZERO : SDL_GPU_BLENDFACTOR_ONE;
            blend.dst_alpha_blendfactor =
                additive ? SDL_GPU_BLENDFACTOR_ONE : SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
        }
    } else if (!state.Depth) {
        log::Fatal("A pipeline without a color target requires a depth target");
    }

    if ((layout.Stride == 0) != layout.Attributes.empty()) {
        log::Fatal("Vertex stride and attributes must both be present or both be absent");
    }

    SDL_GPUVertexBufferDescription binding{};
    binding.slot = 0;
    binding.pitch = layout.Stride;
    binding.input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX;

    std::vector<SDL_GPUVertexAttribute> attributes;
    attributes.reserve(layout.Attributes.size());
    for (const auto& attribute : layout.Attributes) {
        SDL_GPUVertexAttribute input{};
        std::size_t width;
        switch (attribute.Format) {
        case VertexFormat::FLOAT2:
            input.format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2;
            width = 2 * sizeof(float);
            break;
        case VertexFormat::FLOAT3:
            input.format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3;
            width = 3 * sizeof(float);
            break;
        case VertexFormat::FLOAT4:
            input.format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4;
            width = 4 * sizeof(float);
            break;
        default:
            log::Fatal("Unknown vertex format");
        }
        if (attribute.Offset > layout.Stride || width > layout.Stride - attribute.Offset) {
            log::Fatal("Vertex attribute exceeds the stride");
        }
        input.location = attribute.Location;
        input.buffer_slot = binding.slot;
        input.offset = attribute.Offset;
        attributes.push_back(input);
    }

    SDL_GPUGraphicsPipelineCreateInfo info{};
    if (!attributes.empty()) {
        info.vertex_input_state.vertex_buffer_descriptions = &binding;
        info.vertex_input_state.num_vertex_buffers = 1;
        info.vertex_input_state.vertex_attributes = attributes.data();
        info.vertex_input_state.num_vertex_attributes = static_cast<Uint32>(attributes.size());
    }
    info.vertex_shader = vertex_shader.GetNativeShader();
    info.fragment_shader = fragment_shader.GetNativeShader();
    info.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
    if (has_color_) {
        info.target_info.color_target_descriptions = &target;
        info.target_info.num_color_targets = 1;
    }
    info.rasterizer_state.cull_mode = ToSDLCullMode(state.CullMode);
    info.rasterizer_state.fill_mode = ToSDLFillMode(state.FillMode);
    info.rasterizer_state.front_face = SDL_GPU_FRONTFACE_COUNTER_CLOCKWISE;
    if (state.Depth) {
        const auto& depth = *state.Depth;
        info.target_info.has_depth_stencil_target = true;
        if (depth.Format != TextureFormat::DEPTH16_UNORM) {
            log::Fatal("Expected a depth format for the graphics pipeline");
        }
        info.target_info.depth_stencil_format = ToSDLTextureFormat(depth.Format);
        info.depth_stencil_state.enable_depth_test = depth.EnableTest;
        info.depth_stencil_state.enable_depth_write = depth.EnableWrite;
        info.depth_stencil_state.compare_op = ToSDLCompareOp(depth.CompareOp);
    }

    pipeline_ = SDL_CreateGPUGraphicsPipeline(device.GetNativeDevice(), &info);
    if (!pipeline_) {
        log::Fatal("Graphics pipeline creation failed: {}", SDL_GetError());
    }
}

SDLGraphicsPipeline::~SDLGraphicsPipeline() {
    SDL_ReleaseGPUGraphicsPipeline(device_.GetNativeDevice(), pipeline_);
}

} // namespace slop
