#pragma once

#include "engine/rhi/copy_pass.h"

#include <cstdint>

struct SDL_GPUBuffer;
struct SDL_GPUCommandBuffer;
struct SDL_GPUCopyPass;

namespace slop {

class SDLDevice;
class SDLTransferBuffer;

class SDLCopyPass final : public CopyPass {
public:
    SDLCopyPass(SDLDevice& device, SDL_GPUCommandBuffer* command_buffer, bool& pass_active);
    ~SDLCopyPass() override;

    SDLCopyPass(const SDLCopyPass&) = delete;
    SDLCopyPass& operator=(const SDLCopyPass&) = delete;

    void upload(const TransferBuffer& source, std::uint32_t offset,
                const VertexBuffer& destination) override;
    void upload(const TransferBuffer& source, std::uint32_t offset,
                const IndexBuffer& destination) override;
    void upload(const TransferBuffer& source, std::uint32_t offset,
                const Texture& destination) override;

private:
    void upload_to_buffer(const SDLTransferBuffer& source, std::uint32_t offset,
                          SDL_GPUBuffer* destination, std::uint32_t size);

    SDLDevice& device_;
    SDL_GPUCopyPass* pass_;
    bool& pass_active_;
};

} // namespace slop
