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

SDL_GPULoadOp ToSDLLoadOp(LoadOp op) {
    switch (op) {
    case LoadOp::LOAD:
        return SDL_GPU_LOADOP_LOAD;
    case LoadOp::CLEAR:
        return SDL_GPU_LOADOP_CLEAR;
    case LoadOp::DONT_CARE:
        return SDL_GPU_LOADOP_DONT_CARE;
    }
    log::Fatal("Unknown attachment load operation");
}

SDL_GPUStoreOp ToSDLStoreOp(StoreOp op) {
    switch (op) {
    case StoreOp::STORE:
        return SDL_GPU_STOREOP_STORE;
    case StoreOp::DONT_CARE:
        return SDL_GPU_STOREOP_DONT_CARE;
    }
    log::Fatal("Unknown attachment store operation");
}

} // namespace

SDLCommandBuffer::SDLCommandBuffer(SDLDevice& device)
    : device_(device), command_buffer_(SDL_AcquireGPUCommandBuffer(device.GetNativeDevice())) {
    if (!command_buffer_) {
        log::Fatal("Command buffer acquisition failed: {}", SDL_GetError());
    }
}

SDLCommandBuffer::~SDLCommandBuffer() {
    if (!command_buffer_) {
        return;
    }

    // Once a texture is acquired, SDL requires submission even during exception unwinding.
    if (swapchain_texture_) {
        if (!SDL_SubmitGPUCommandBuffer(command_buffer_)) {
            log::Error("Command buffer submission failed: {}", SDL_GetError());
        }
    } else if (!SDL_CancelGPUCommandBuffer(command_buffer_)) {
        log::Error("Command buffer cancellation failed: {}", SDL_GetError());
    }
}

std::unique_ptr<CopyPass> SDLCommandBuffer::BeginCopyPass() {
    if (!command_buffer_ || pass_active_) {
        log::Fatal("Cannot begin a copy pass on this command buffer");
    }
    return std::make_unique<SDLCopyPass>(device_, command_buffer_, pass_active_);
}

TextureSize SDLCommandBuffer::AcquireSwapchainTexture(const Swapchain& swapchain) {
    if (!command_buffer_ || pass_active_ || swapchain_texture_) {
        log::Fatal("Expected a fresh command buffer for swapchain acquisition");
    }

    if (!SDL_WaitAndAcquireGPUSwapchainTexture(
            command_buffer_, SDLResource<SDLSwapchain>(swapchain, device_).GetNativeWindow(),
            &swapchain_texture_, &size_.Width, &size_.Height)) {
        log::Fatal("Swapchain acquisition failed: {}", SDL_GetError());
    }
    return swapchain_texture_ ? size_ : TextureSize{};
}

std::unique_ptr<RenderPass>
SDLCommandBuffer::BeginRenderPass(std::optional<ColorAttachment> color,
                                  std::optional<DepthAttachment> depth) {
    if (!command_buffer_ || pass_active_ || (!color && !depth)) {
        log::Fatal("Expected an idle command buffer and at least one attachment");
    }

    TextureSize pass_size{};
    SDL_GPUColorTargetInfo target{};
    std::optional<TextureFormat> color_format;
    if (color) {
        if (color->Texture) {
            const auto& texture = SDLResource<SDLTexture>(*color->Texture, device_);
            if (!HasUsage(texture.GetUsage(), TextureUsageFlags::COLOR_TARGET)) {
                log::Fatal("Expected a color target");
            }
            pass_size = {texture.GetWidth(), texture.GetHeight()};
            color_format = texture.GetFormat();
            target.texture = texture.GetNativeTexture();
            target.cycle = color->LoadOp != LoadOp::LOAD;
        } else {
            if (!swapchain_texture_) {
                log::Fatal("Acquire the swapchain texture before rendering to it");
            }
            pass_size = size_;
            target.texture = swapchain_texture_;
        }
        const auto& clear = color->ClearColor;
        target.clear_color = {clear.R, clear.G, clear.B, clear.A};
        target.load_op = ToSDLLoadOp(color->LoadOp);
        target.store_op = ToSDLStoreOp(color->StoreOp);
    }

    SDL_GPUDepthStencilTargetInfo depth_target{};
    if (depth) {
        const auto& texture = depth->Texture;
        if (!HasUsage(texture.GetUsage(), TextureUsageFlags::DEPTH_STENCIL_TARGET)) {
            log::Fatal("Expected a depth target");
        }
        if (color &&
            (texture.GetWidth() != pass_size.Width || texture.GetHeight() != pass_size.Height)) {
            log::Fatal("Color and depth attachment sizes must match");
        }
        pass_size = {texture.GetWidth(), texture.GetHeight()};
        depth_target.texture = SDLResource<SDLTexture>(texture, device_).GetNativeTexture();
        depth_target.clear_depth = depth->ClearDepth;
        depth_target.load_op = ToSDLLoadOp(depth->LoadOp);
        depth_target.store_op = ToSDLStoreOp(depth->StoreOp);
        depth_target.stencil_load_op = SDL_GPU_LOADOP_DONT_CARE;
        depth_target.stencil_store_op = SDL_GPU_STOREOP_DONT_CARE;
        // LOAD needs the backing texture written by the previous pass.
        depth_target.cycle = depth->LoadOp != LoadOp::LOAD;
    }

    return std::make_unique<SDLRenderPass>(device_, command_buffer_, color ? &target : nullptr,
                                           color_format, depth ? &depth_target : nullptr,
                                           pass_active_, stats_,
                                           static_cast<float>(pass_size.Width) / pass_size.Height);
}

void SDLCommandBuffer::PushVertexUniformData(std::uint32_t slot, std::span<const std::byte> data) {
    if (!command_buffer_) {
        log::Fatal("Command buffer already submitted");
    }
    if (data.empty() || data.size_bytes() > UINT32_MAX) {
        log::Fatal("Invalid vertex uniform data size");
    }
    SDL_PushGPUVertexUniformData(command_buffer_, slot, data.data(),
                                 static_cast<Uint32>(data.size_bytes()));
}

void SDLCommandBuffer::PushFragmentUniformData(std::uint32_t slot,
                                               std::span<const std::byte> data) {
    if (!command_buffer_) {
        log::Fatal("Command buffer already submitted");
    }
    if (data.empty() || data.size_bytes() > UINT32_MAX) {
        log::Fatal("Invalid fragment uniform data size");
    }
    SDL_PushGPUFragmentUniformData(command_buffer_, slot, data.data(),
                                   static_cast<Uint32>(data.size_bytes()));
}

void SDLCommandBuffer::Submit() {
    if (!command_buffer_) {
        log::Fatal("Command buffer already submitted");
    }
    if (pass_active_) {
        log::Fatal("End the active pass before submission");
    }

    const bool submitted = SDL_SubmitGPUCommandBuffer(command_buffer_);
    // SDL invalidates the handle even when submission fails.
    command_buffer_ = nullptr;
    if (!submitted) {
        log::Fatal("Command buffer submission failed: {}", SDL_GetError());
    }
}

} // namespace slop
