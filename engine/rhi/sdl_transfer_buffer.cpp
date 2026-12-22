#include "engine/rhi/sdl_transfer_buffer.h"

#include "engine/rhi/sdl_device.h"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_gpu.h>

#include <cstring>
#include <stdexcept>
#include <string>

namespace slop {

SDLTransferBuffer::SDLTransferBuffer(SDLDevice& device, std::span<const std::byte> data)
    : device_(device) {
    if (data.empty() || data.size_bytes() > UINT32_MAX) {
        throw std::invalid_argument("Invalid transfer buffer size");
    }
    size_ = static_cast<std::uint32_t>(data.size_bytes());

    SDL_GPUTransferBufferCreateInfo info{};
    info.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
    info.size = size_;
    auto* gpu = device_.get_native_device();
    buffer_ = SDL_CreateGPUTransferBuffer(gpu, &info);
    if (!buffer_) {
        throw std::runtime_error(std::string("Transfer buffer creation failed: ") + SDL_GetError());
    }

    void* mapped = SDL_MapGPUTransferBuffer(gpu, buffer_, false);
    if (!mapped) {
        const std::string error = SDL_GetError();
        SDL_ReleaseGPUTransferBuffer(gpu, buffer_);
        throw std::runtime_error("Transfer buffer mapping failed: " + error);
    }
    std::memcpy(mapped, data.data(), size_);
    SDL_UnmapGPUTransferBuffer(gpu, buffer_);
}

SDLTransferBuffer::~SDLTransferBuffer() {
    // SDL defers destruction until the submitted copy no longer uses this buffer.
    SDL_ReleaseGPUTransferBuffer(device_.get_native_device(), buffer_);
}

} // namespace slop
