#include "engine/rhi/sdl_copy_pass.h"

#include "engine/rhi/sdl_index_buffer.h"
#include "engine/rhi/sdl_resource.h"
#include "engine/rhi/sdl_texture.h"
#include "engine/rhi/sdl_transfer_buffer.h"
#include "engine/rhi/sdl_vertex_buffer.h"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_gpu.h>

#include <stdexcept>
#include <string>

namespace slop {

SDLCopyPass::SDLCopyPass(SDLDevice& device, SDL_GPUCommandBuffer* command_buffer, bool& pass_active)
    : device_(device), pass_(SDL_BeginGPUCopyPass(command_buffer)), pass_active_(pass_active) {
    if (!pass_) {
        throw std::runtime_error(std::string("Copy pass creation failed: ") + SDL_GetError());
    }
    pass_active_ = true;
}

SDLCopyPass::~SDLCopyPass() {
    SDL_EndGPUCopyPass(pass_);
    pass_active_ = false;
}

void SDLCopyPass::upload(const TransferBuffer& source, std::uint32_t offset,
                         const VertexBuffer& destination) {
    const auto& buffer = sdl_resource<SDLVertexBuffer>(destination, device_);
    upload_to_buffer(sdl_resource<SDLTransferBuffer>(source, device_), offset,
                     buffer.get_native_buffer(), buffer.get_size());
}

void SDLCopyPass::upload(const TransferBuffer& source, std::uint32_t offset,
                         const IndexBuffer& destination) {
    const auto& buffer = sdl_resource<SDLIndexBuffer>(destination, device_);
    upload_to_buffer(sdl_resource<SDLTransferBuffer>(source, device_), offset,
                     buffer.get_native_buffer(), buffer.get_size());
}

void SDLCopyPass::upload_to_buffer(const SDLTransferBuffer& source, std::uint32_t offset,
                                   SDL_GPUBuffer* destination, std::uint32_t size) {
    if (offset % 4 != 0 || offset > source.get_size() || size > source.get_size() - offset) {
        throw std::invalid_argument("Invalid transfer buffer range");
    }

    SDL_GPUTransferBufferLocation from{};
    from.offset = offset;
    from.transfer_buffer = source.get_native_buffer();
    SDL_GPUBufferRegion to{};
    to.buffer = destination;
    to.size = size;

    SDL_UploadToGPUBuffer(pass_, &from, &to, false);
}

void SDLCopyPass::upload(const TransferBuffer& source, std::uint32_t offset,
                         const Texture& destination) {
    const auto& texture = sdl_resource<SDLTexture>(destination, device_);
    const auto& transfer = sdl_resource<SDLTransferBuffer>(source, device_);
    const auto pixels = std::uint64_t{texture.get_width()} * texture.get_height();
    if (texture.get_usage() != TextureUsage::SAMPLED ||
        texture.get_format() != TextureFormat::RGBA8_UNORM || pixels > UINT32_MAX / 4 ||
        offset % 4 != 0 || offset > transfer.get_size() ||
        pixels * 4 > transfer.get_size() - offset) {
        throw std::invalid_argument(
            "Expected one tightly packed RGBA8 image for a sampled texture");
    }

    SDL_GPUTextureTransferInfo from{};
    from.offset = offset;
    from.transfer_buffer = transfer.get_native_buffer();
    SDL_GPUTextureRegion to{};
    to.texture = texture.get_native_texture();
    to.w = texture.get_width();
    to.h = texture.get_height();
    to.d = 1;

    SDL_UploadToGPUTexture(pass_, &from, &to, false);
}

} // namespace slop
