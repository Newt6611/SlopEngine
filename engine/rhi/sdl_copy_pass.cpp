#include "engine/rhi/sdl_copy_pass.h"

#include "engine/core/logger.h"
#include "engine/rhi/sdl_index_buffer.h"
#include "engine/rhi/sdl_resource.h"
#include "engine/rhi/sdl_texture.h"
#include "engine/rhi/sdl_transfer_buffer.h"
#include "engine/rhi/sdl_vertex_buffer.h"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_gpu.h>

namespace slop {

SDLCopyPass::SDLCopyPass(SDLDevice& device, SDL_GPUCommandBuffer* command_buffer, bool& pass_active)
    : device_(device), pass_(SDL_BeginGPUCopyPass(command_buffer)), pass_active_(pass_active) {
    if (!pass_) {
        log::Fatal("Copy pass creation failed: {}", SDL_GetError());
    }
    pass_active_ = true;
}

SDLCopyPass::~SDLCopyPass() {
    SDL_EndGPUCopyPass(pass_);
    pass_active_ = false;
}

void SDLCopyPass::Upload(const TransferBuffer& source, std::uint32_t offset,
                         const VertexBuffer& destination) {
    const auto& buffer = SDLResource<SDLVertexBuffer>(destination, device_);
    UploadToBuffer(SDLResource<SDLTransferBuffer>(source, device_), offset,
                   buffer.GetNativeBuffer(), buffer.GetSize());
}

void SDLCopyPass::Upload(const TransferBuffer& source, std::uint32_t offset,
                         const IndexBuffer& destination) {
    const auto& buffer = SDLResource<SDLIndexBuffer>(destination, device_);
    UploadToBuffer(SDLResource<SDLTransferBuffer>(source, device_), offset,
                   buffer.GetNativeBuffer(), buffer.GetSize());
}

void SDLCopyPass::UploadToBuffer(const SDLTransferBuffer& source, std::uint32_t offset,
                                 SDL_GPUBuffer* destination, std::uint32_t size) {
    if (offset % 4 != 0 || offset > source.GetSize() || size > source.GetSize() - offset) {
        log::Fatal("Invalid transfer buffer range");
    }

    SDL_GPUTransferBufferLocation from{};
    from.offset = offset;
    from.transfer_buffer = source.GetNativeBuffer();
    SDL_GPUBufferRegion to{};
    to.buffer = destination;
    to.size = size;

    // Full replacements can cycle to fresh storage while earlier frames still read the buffer.
    SDL_UploadToGPUBuffer(pass_, &from, &to, true);
}

void SDLCopyPass::Upload(const TransferBuffer& source, std::uint32_t offset,
                         const Texture& destination) {
    const auto& texture = SDLResource<SDLTexture>(destination, device_);
    const auto& transfer = SDLResource<SDLTransferBuffer>(source, device_);
    const auto pixels = std::uint64_t{texture.GetWidth()} * texture.GetHeight();
    if (!HasUsage(texture.GetUsage(), TextureUsageFlags::SAMPLED) ||
        !IsRGBA8(texture.GetFormat()) || pixels > UINT32_MAX / 4 || offset % 4 != 0 ||
        offset > transfer.GetSize() || pixels * 4 > transfer.GetSize() - offset) {
        log::Fatal("Expected one tightly packed RGBA8 image for a sampled texture");
    }

    SDL_GPUTextureTransferInfo from{};
    from.offset = offset;
    from.transfer_buffer = transfer.GetNativeBuffer();
    SDL_GPUTextureRegion to{};
    to.texture = texture.GetNativeTexture();
    to.w = texture.GetWidth();
    to.h = texture.GetHeight();
    to.d = 1;

    SDL_UploadToGPUTexture(pass_, &from, &to, false);
}

} // namespace slop
