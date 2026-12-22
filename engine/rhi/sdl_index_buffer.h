#pragma once

#include "engine/rhi/index_buffer.h"

struct SDL_GPUBuffer;

namespace slop {

class SDLDevice;

class SDLIndexBuffer final : public IndexBuffer {
public:
    SDLIndexBuffer(SDLDevice& device, std::uint32_t size);
    ~SDLIndexBuffer() override;

    SDLIndexBuffer(const SDLIndexBuffer&) = delete;
    SDLIndexBuffer& operator=(const SDLIndexBuffer&) = delete;

    [[nodiscard]] std::uint32_t GetSize() const override { return size_; }
    [[nodiscard]] SDL_GPUBuffer* GetNativeBuffer() const { return buffer_; }

    [[nodiscard]] const SDLDevice& GetDevice() const { return device_; }

private:
    SDLDevice& device_;
    std::uint32_t size_;
    SDL_GPUBuffer* buffer_ = nullptr;
};

} // namespace slop
