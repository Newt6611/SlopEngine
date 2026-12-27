#pragma once

#include "engine/rhi/copy_pass.h"

#include <cstdint>
#include <vector>

struct SDL_GPUTexture;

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

    using CopyPass::Upload;
    void Upload(const TransferBuffer& source, std::uint32_t source_offset,
                const VertexBuffer& destination, std::uint32_t destination_offset,
                std::uint32_t size, bool discard = false) override;
    void Upload(const TransferBuffer& source, std::uint32_t source_offset,
                const IndexBuffer& destination, std::uint32_t destination_offset,
                std::uint32_t size, bool discard = false) override;
    void Upload(const TransferBuffer& source, std::uint32_t offset,
                const Texture& destination) override;

private:
    void UploadToBuffer(const SDLTransferBuffer& source, std::uint32_t source_offset,
                        SDL_GPUBuffer* destination, std::uint32_t capacity,
                        std::uint32_t destination_offset, std::uint32_t size, bool discard);

    SDLDevice& device_;
    SDL_GPUCommandBuffer* commands_;
    SDL_GPUCopyPass* pass_;
    std::vector<SDL_GPUTexture*> mipmaps_;
    bool& pass_active_;
};

} // namespace slop
