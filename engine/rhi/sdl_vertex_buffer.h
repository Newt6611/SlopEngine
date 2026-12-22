#pragma once

#include "engine/rhi/vertex_buffer.h"

struct SDL_GPUBuffer;

namespace slop {

class SDLDevice;

class SDLVertexBuffer final : public VertexBuffer {
public:
    SDLVertexBuffer(SDLDevice& device, std::uint32_t size);
    ~SDLVertexBuffer() override;

    SDLVertexBuffer(const SDLVertexBuffer&) = delete;
    SDLVertexBuffer& operator=(const SDLVertexBuffer&) = delete;

    [[nodiscard]] std::uint32_t GetSize() const override { return size_; }
    [[nodiscard]] SDL_GPUBuffer* GetNativeBuffer() const { return buffer_; }

    [[nodiscard]] const SDLDevice& GetDevice() const { return device_; }

private:
    SDLDevice& device_;
    std::uint32_t size_;
    SDL_GPUBuffer* buffer_ = nullptr;
};

} // namespace slop
