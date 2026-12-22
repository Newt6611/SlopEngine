#pragma once

#include "engine/rhi/transfer_buffer.h"

#include <cstddef>
#include <cstdint>
#include <span>

struct SDL_GPUTransferBuffer;

namespace slop {

class SDLDevice;

class SDLTransferBuffer final : public TransferBuffer {
public:
    SDLTransferBuffer(SDLDevice& device, std::span<const std::byte> data);
    ~SDLTransferBuffer() override;

    SDLTransferBuffer(const SDLTransferBuffer&) = delete;
    SDLTransferBuffer& operator=(const SDLTransferBuffer&) = delete;

    [[nodiscard]] std::uint32_t get_size() const override { return size_; }
    [[nodiscard]] SDL_GPUTransferBuffer* get_native_buffer() const { return buffer_; }

    [[nodiscard]] const SDLDevice& get_device() const { return device_; }

private:
    SDLDevice& device_;
    std::uint32_t size_;
    SDL_GPUTransferBuffer* buffer_ = nullptr;
};

} // namespace slop
