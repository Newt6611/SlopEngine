#include "engine/rhi/sdl_vertex_buffer.h"

#include "engine/rhi/sdl_device.h"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_gpu.h>

#include <stdexcept>
#include <string>

namespace slop {

SDLVertexBuffer::SDLVertexBuffer(SDLDevice& device, std::uint32_t size)
    : device_(device), size_(size) {
    if (size == 0) {
        throw std::invalid_argument("Invalid vertex buffer size");
    }

    SDL_GPUBufferCreateInfo info{};
    info.usage = SDL_GPU_BUFFERUSAGE_VERTEX;
    info.size = size;
    buffer_ = SDL_CreateGPUBuffer(device_.get_native_device(), &info);
    if (!buffer_) {
        throw std::runtime_error(std::string("Vertex buffer creation failed: ") + SDL_GetError());
    }
}

SDLVertexBuffer::~SDLVertexBuffer() { SDL_ReleaseGPUBuffer(device_.get_native_device(), buffer_); }

} // namespace slop
