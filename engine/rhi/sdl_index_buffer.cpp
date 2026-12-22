#include "engine/rhi/sdl_index_buffer.h"

#include "engine/core/logger.h"
#include "engine/rhi/sdl_device.h"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_gpu.h>

namespace slop {

SDLIndexBuffer::SDLIndexBuffer(SDLDevice& device, std::uint32_t size)
    : device_(device), size_(size) {
    if (size == 0 || size % sizeof(std::uint16_t) != 0) {
        log::Fatal("Invalid index buffer size");
    }

    SDL_GPUBufferCreateInfo info{};
    info.usage = SDL_GPU_BUFFERUSAGE_INDEX;
    info.size = size;
    buffer_ = SDL_CreateGPUBuffer(device_.GetNativeDevice(), &info);
    if (!buffer_) {
        log::Fatal("Index buffer creation failed: {}", SDL_GetError());
    }
}

SDLIndexBuffer::~SDLIndexBuffer() { SDL_ReleaseGPUBuffer(device_.GetNativeDevice(), buffer_); }

} // namespace slop
