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
    SDLTransferBuffer(SDLDevice& device, std::uint32_t size);
    ~SDLTransferBuffer() override;

    SDLTransferBuffer(const SDLTransferBuffer&) = delete;
    SDLTransferBuffer& operator=(const SDLTransferBuffer&) = delete;

    [[nodiscard]] std::uint32_t GetSize() const override { return size_; }
    [[nodiscard]] std::span<std::byte> Map() override;
    void Unmap() override;
    [[nodiscard]] SDL_GPUTransferBuffer* GetNativeBuffer() const;

    [[nodiscard]] const SDLDevice& GetDevice() const { return device_; }

private:
    SDLDevice& device_;
    std::uint32_t size_;
    bool mapped_ = false;
    SDL_GPUTransferBuffer* buffer_ = nullptr;
};

} // namespace slop
