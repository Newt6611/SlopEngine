#include "engine/rhi/sdl_command_buffer.h"

#include "engine/rhi/sdl_device.h"
#include "engine/rhi/sdl_index_buffer.h"
#include "engine/rhi/sdl_render_pass.h"
#include "engine/rhi/sdl_resource.h"
#include "engine/rhi/sdl_swapchain.h"
#include "engine/rhi/sdl_texture.h"
#include "engine/rhi/sdl_transfer_buffer.h"
#include "engine/rhi/sdl_vertex_buffer.h"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_gpu.h>

#include <cstdio>
#include <stdexcept>
#include <string>

namespace slop {

SDLCommandBuffer::SDLCommandBuffer(SDLDevice& device)
    : device_(device), command_buffer_(SDL_AcquireGPUCommandBuffer(device.get_native_device())) {
    if (!command_buffer_) {
        throw std::runtime_error(std::string("Command buffer acquisition failed: ") +
                                 SDL_GetError());
    }
}

SDLCommandBuffer::~SDLCommandBuffer() {
    if (!command_buffer_) {
        return;
    }

    // Once a texture is acquired, SDL requires submission even during exception unwinding.
    if (swapchain_texture_) {
        if (!SDL_SubmitGPUCommandBuffer(command_buffer_)) {
            std::fprintf(stderr, "Command buffer submission failed: %s\n", SDL_GetError());
        }
    } else if (!SDL_CancelGPUCommandBuffer(command_buffer_)) {
        std::fprintf(stderr, "Command buffer cancellation failed: %s\n", SDL_GetError());
    }
}

void SDLCommandBuffer::upload_to_buffer(const TransferBuffer& source,
                                        const VertexBuffer& destination) {
    const auto& buffer = sdl_resource<SDLVertexBuffer>(destination, device_);
    upload_to_buffer(sdl_resource<SDLTransferBuffer>(source, device_), buffer.get_native_buffer(),
                     buffer.get_size());
}

void SDLCommandBuffer::upload_to_buffer(const TransferBuffer& source,
                                        const IndexBuffer& destination) {
    const auto& buffer = sdl_resource<SDLIndexBuffer>(destination, device_);
    upload_to_buffer(sdl_resource<SDLTransferBuffer>(source, device_), buffer.get_native_buffer(),
                     buffer.get_size());
}

void SDLCommandBuffer::upload_to_buffer(const SDLTransferBuffer& source, SDL_GPUBuffer* destination,
                                        std::uint32_t size) {
    if (!command_buffer_ || pass_active_) {
        throw std::logic_error("Cannot begin a copy pass on this command buffer");
    }
    if (source.get_size() != size) {
        throw std::invalid_argument("Upload size must match the destination buffer");
    }

    SDL_GPUTransferBufferLocation from{};
    from.transfer_buffer = source.get_native_buffer();
    SDL_GPUBufferRegion to{};
    to.buffer = destination;
    to.size = source.get_size();

    auto* pass = SDL_BeginGPUCopyPass(command_buffer_);
    if (!pass) {
        throw std::runtime_error(std::string("Copy pass creation failed: ") + SDL_GetError());
    }
    SDL_UploadToGPUBuffer(pass, &from, &to, false);
    SDL_EndGPUCopyPass(pass);
}

TextureSize SDLCommandBuffer::acquire_swapchain_texture(const Swapchain& swapchain) {
    if (!command_buffer_ || swapchain_texture_) {
        throw std::logic_error("Expected a fresh command buffer for swapchain acquisition");
    }

    if (!SDL_WaitAndAcquireGPUSwapchainTexture(
            command_buffer_, sdl_resource<SDLSwapchain>(swapchain, device_).get_native_window(),
            &swapchain_texture_, &size_.width, &size_.height)) {
        throw std::runtime_error(std::string("Swapchain acquisition failed: ") + SDL_GetError());
    }
    return swapchain_texture_ ? size_ : TextureSize{};
}

std::unique_ptr<RenderPass> SDLCommandBuffer::begin_render_pass(const Texture& depth_texture,
                                                                color clear_color) {
    if (!command_buffer_ || pass_active_ || !swapchain_texture_) {
        throw std::logic_error("Expected an acquired swapchain texture and no active pass");
    }
    if (depth_texture.get_usage() != TextureUsage::DEPTH_STENCIL_TARGET ||
        depth_texture.get_width() != size_.width || depth_texture.get_height() != size_.height) {
        throw std::invalid_argument("Expected a depth target matching the swapchain size");
    }

    SDL_GPUColorTargetInfo target{};
    target.texture = swapchain_texture_;
    target.clear_color = {clear_color.r, clear_color.g, clear_color.b, clear_color.a};
    target.load_op = SDL_GPU_LOADOP_CLEAR;
    target.store_op = SDL_GPU_STOREOP_STORE;

    SDL_GPUDepthStencilTargetInfo depth{};
    depth.texture = sdl_resource<SDLTexture>(depth_texture, device_).get_native_texture();
    depth.clear_depth = 1.0f;
    depth.load_op = SDL_GPU_LOADOP_CLEAR;
    depth.store_op = SDL_GPU_STOREOP_DONT_CARE;
    depth.stencil_load_op = SDL_GPU_LOADOP_DONT_CARE;
    depth.stencil_store_op = SDL_GPU_STOREOP_DONT_CARE;
    // Each pass starts fresh, so SDL can use another backing texture if one is still in flight.
    depth.cycle = true;

    return std::make_unique<SDLRenderPass>(device_, command_buffer_, target, depth, pass_active_,
                                           static_cast<float>(size_.width) / size_.height);
}

void SDLCommandBuffer::push_vertex_uniform_data(std::uint32_t slot,
                                                std::span<const std::byte> data) {
    if (!command_buffer_) {
        throw std::logic_error("Command buffer already submitted");
    }
    if (data.empty() || data.size_bytes() > UINT32_MAX) {
        throw std::invalid_argument("Invalid vertex uniform data size");
    }
    SDL_PushGPUVertexUniformData(command_buffer_, slot, data.data(),
                                 static_cast<Uint32>(data.size_bytes()));
}

void SDLCommandBuffer::submit() {
    if (!command_buffer_) {
        throw std::logic_error("Command buffer already submitted");
    }
    if (pass_active_) {
        throw std::logic_error("End the render pass before submission");
    }

    const bool submitted = SDL_SubmitGPUCommandBuffer(command_buffer_);
    // SDL invalidates the handle even when submission fails.
    command_buffer_ = nullptr;
    if (!submitted) {
        throw std::runtime_error(std::string("Command buffer submission failed: ") +
                                 SDL_GetError());
    }
}

} // namespace slop
