#include "engine/rhi/sdl_transfer_buffer.h"

#include "engine/rhi/sdl_device.h"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_gpu.h>

#include <stdexcept>
#include <string>

namespace slop {

SDLTransferBuffer::SDLTransferBuffer(SDLDevice& device, std::uint32_t size)
    : device_(device), size_(size) {
    if (size_ == 0) {
        throw std::invalid_argument("Invalid transfer buffer size");
    }

    SDL_GPUTransferBufferCreateInfo info{};
    info.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
    info.size = size_;
    auto* gpu = device_.get_native_device();
    buffer_ = SDL_CreateGPUTransferBuffer(gpu, &info);
    if (!buffer_) {
        throw std::runtime_error(std::string("Transfer buffer creation failed: ") + SDL_GetError());
    }
}

std::span<std::byte> SDLTransferBuffer::map() {
    if (mapped_) {
        throw std::logic_error("Transfer buffer is already mapped");
    }
    auto* data = SDL_MapGPUTransferBuffer(device_.get_native_device(), buffer_, false);
    if (!data) {
        throw std::runtime_error(std::string("Transfer buffer mapping failed: ") + SDL_GetError());
    }
    mapped_ = true;
    return {static_cast<std::byte*>(data), size_};
}

void SDLTransferBuffer::unmap() {
    if (!mapped_) {
        throw std::logic_error("Transfer buffer is not mapped");
    }
    SDL_UnmapGPUTransferBuffer(device_.get_native_device(), buffer_);
    mapped_ = false;
}

SDL_GPUTransferBuffer* SDLTransferBuffer::get_native_buffer() const {
    if (mapped_) {
        throw std::logic_error("Unmap the transfer buffer before recording copies");
    }
    return buffer_;
}

SDLTransferBuffer::~SDLTransferBuffer() {
    if (mapped_) {
        unmap();
    }
    // SDL retains the native buffer for recorded copies, even before submission.
    SDL_ReleaseGPUTransferBuffer(device_.get_native_device(), buffer_);
}

} // namespace slop
