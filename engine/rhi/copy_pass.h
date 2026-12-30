#pragma once

#include "engine/rhi/texture.h"

#include <cstdint>

namespace slop {

class Buffer;

class CopyPass {
public:
    virtual ~CopyPass() = default;

    // Sizes and offsets are in bytes.
    virtual void CopyBufferToBuffer(const Buffer& source, const Buffer& destination,
                                    std::uint32_t size, std::uint32_t source_offset = 0,
                                    std::uint32_t destination_offset = 0) = 0;
    virtual void CopyBufferToTexture(const Buffer& source, const Texture& destination,
                                     std::uint32_t source_offset = 0) = 0;
    // Copy raw color texels from (x, y) at mip zero into tightly packed rows at byte zero.
    virtual void CopyTextureToBuffer(const Texture& source, std::uint32_t x, std::uint32_t y,
                                     const Buffer& destination, TextureSize size = {1, 1}) = 0;
};

} // namespace slop
