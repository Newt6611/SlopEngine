#include "engine/rhi/sdl_command_buffer.h"

#include "engine/core/logger.h"
#include "engine/rhi/sdl_copy_pass.h"
#include "engine/rhi/sdl_device.h"
#include "engine/rhi/sdl_render_pass.h"
#include "engine/rhi/sdl_resource.h"
#include "engine/rhi/sdl_swapchain.h"
#include "engine/rhi/sdl_texture.h"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_gpu.h>

namespace slop {
namespace {

SDL_GPULoadOp to_sdl_load_op(LoadOp op) {
    switch (op) {
    case LoadOp::LOAD:
        return SDL_GPU_LOADOP_LOAD;
    case LoadOp::CLEAR:
        return SDL_GPU_LOADOP_CLEAR;
    case LoadOp::DONT_CARE:
        return SDL_GPU_LOADOP_DONT_CARE;
    }
    log::fatal("Unknown attachment load operation");
}

SDL_GPUStoreOp to_sdl_store_op(StoreOp op) {
    switch (op) {
    case StoreOp::STORE:
        return SDL_GPU_STOREOP_STORE;
    case StoreOp::DONT_CARE:
        return SDL_GPU_STOREOP_DONT_CARE;
    }
    log::fatal("Unknown attachment store operation");
}

} // namespace

SDLCommandBuffer::SDLCommandBuffer(SDLDevice& device)
    : device_(device), command_buffer_(SDL_AcquireGPUCommandBuffer(device.get_native_device())) {
    if (!command_buffer_) {
        log::fatal("Command buffer acquisition failed: {}", SDL_GetError());
    }
}

SDLCommandBuffer::~SDLCommandBuffer() {
    if (!command_buffer_) {
        return;
    }

    // Once a texture is acquired, SDL requires submission even during exception unwinding.
    if (swapchain_texture_) {
        if (!SDL_SubmitGPUCommandBuffer(command_buffer_)) {
            log::error("Command buffer submission failed: {}", SDL_GetError());
        }
    } else if (!SDL_CancelGPUCommandBuffer(command_buffer_)) {
        log::error("Command buffer cancellation failed: {}", SDL_GetError());
    }
}

std::unique_ptr<CopyPass> SDLCommandBuffer::begin_copy_pass() {
    if (!command_buffer_ || pass_active_) {
        log::fatal("Cannot begin a copy pass on this command buffer");
    }
    return std::make_unique<SDLCopyPass>(device_, command_buffer_, pass_active_);
}

TextureSize SDLCommandBuffer::acquire_swapchain_texture(const Swapchain& swapchain) {
    if (!command_buffer_ || pass_active_ || swapchain_texture_) {
        log::fatal("Expected a fresh command buffer for swapchain acquisition");
    }

    if (!SDL_WaitAndAcquireGPUSwapchainTexture(
            command_buffer_, sdl_resource<SDLSwapchain>(swapchain, device_).get_native_window(),
            &swapchain_texture_, &size_.width, &size_.height)) {
        log::fatal("Swapchain acquisition failed: {}", SDL_GetError());
    }
    return swapchain_texture_ ? size_ : TextureSize{};
}

std::unique_ptr<RenderPass>
SDLCommandBuffer::begin_render_pass(const ColorAttachment& color,
                                    std::optional<DepthAttachment> depth) {
    if (!command_buffer_ || pass_active_ || !swapchain_texture_) {
        log::fatal("Expected an acquired swapchain texture and no active pass");
    }
    SDL_GPUColorTargetInfo target{};
    target.texture = swapchain_texture_;
    const auto& clear = color.clear_color;
    target.clear_color = {clear.r, clear.g, clear.b, clear.a};
    target.load_op = to_sdl_load_op(color.load_op);
    target.store_op = to_sdl_store_op(color.store_op);

    SDL_GPUDepthStencilTargetInfo depth_target{};
    if (depth) {
        const auto& texture = depth->texture;
        if (texture.get_usage() != TextureUsage::DEPTH_STENCIL_TARGET ||
            texture.get_width() != size_.width || texture.get_height() != size_.height) {
            log::fatal("Expected a depth target matching the swapchain size");
        }
        depth_target.texture = sdl_resource<SDLTexture>(texture, device_).get_native_texture();
        depth_target.clear_depth = depth->clear_depth;
        depth_target.load_op = to_sdl_load_op(depth->load_op);
        depth_target.store_op = to_sdl_store_op(depth->store_op);
        depth_target.stencil_load_op = SDL_GPU_LOADOP_DONT_CARE;
        depth_target.stencil_store_op = SDL_GPU_STOREOP_DONT_CARE;
        // LOAD needs the backing texture written by the previous pass.
        depth_target.cycle = depth->load_op != LoadOp::LOAD;
    }

    return std::make_unique<SDLRenderPass>(device_, command_buffer_, target,
                                           depth ? &depth_target : nullptr, pass_active_,
                                           static_cast<float>(size_.width) / size_.height);
}

void SDLCommandBuffer::push_vertex_uniform_data(std::uint32_t slot,
                                                std::span<const std::byte> data) {
    if (!command_buffer_) {
        log::fatal("Command buffer already submitted");
    }
    if (data.empty() || data.size_bytes() > UINT32_MAX) {
        log::fatal("Invalid vertex uniform data size");
    }
    SDL_PushGPUVertexUniformData(command_buffer_, slot, data.data(),
                                 static_cast<Uint32>(data.size_bytes()));
}

void SDLCommandBuffer::push_fragment_uniform_data(std::uint32_t slot,
                                                  std::span<const std::byte> data) {
    if (!command_buffer_) {
        log::fatal("Command buffer already submitted");
    }
    if (data.empty() || data.size_bytes() > UINT32_MAX) {
        log::fatal("Invalid fragment uniform data size");
    }
    SDL_PushGPUFragmentUniformData(command_buffer_, slot, data.data(),
                                   static_cast<Uint32>(data.size_bytes()));
}

void SDLCommandBuffer::submit() {
    if (!command_buffer_) {
        log::fatal("Command buffer already submitted");
    }
    if (pass_active_) {
        log::fatal("End the active pass before submission");
    }

    const bool submitted = SDL_SubmitGPUCommandBuffer(command_buffer_);
    // SDL invalidates the handle even when submission fails.
    command_buffer_ = nullptr;
    if (!submitted) {
        log::fatal("Command buffer submission failed: {}", SDL_GetError());
    }
}

} // namespace slop
