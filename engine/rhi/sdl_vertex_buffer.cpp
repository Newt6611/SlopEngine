#include "engine/rhi/sdl_vertex_buffer.h"

#include "engine/core/logger.h"
#include "engine/rhi/sdl_device.h"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_gpu.h>

namespace slop {

SDLVertexBuffer::SDLVertexBuffer(SDLDevice& device, std::uint32_t size)
    : device_(device), size_(size) {
    if (size == 0) {
        log::Fatal("Invalid vertex buffer size");
    }

    SDL_GPUBufferCreateInfo info{};
    info.usage = SDL_GPU_BUFFERUSAGE_VERTEX;
    info.size = size;
    buffer_ = SDL_CreateGPUBuffer(device_.GetNativeDevice(), &info);
    if (!buffer_) {
        log::Fatal("Vertex buffer creation failed: {}", SDL_GetError());
    }
}

SDLVertexBuffer::~SDLVertexBuffer() { SDL_ReleaseGPUBuffer(device_.GetNativeDevice(), buffer_); }

} // namespace slop
