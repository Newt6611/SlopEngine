#pragma once

#include "engine/rhi/index_buffer.h"
#include "engine/rhi/vertex_buffer.h"

#include <cstdint>

namespace slop {

class Texture;
class TransferBuffer;

class CopyPass {
public:
    virtual ~CopyPass() = default;

    // Offsets and sizes are in bytes. Discard allows fresh storage when no
    // previous contents are needed, including bytes outside the written range.
    virtual void Upload(const TransferBuffer& source, std::uint32_t source_offset,
                        const VertexBuffer& destination, std::uint32_t destination_offset,
                        std::uint32_t size, bool discard = false) = 0;
    virtual void Upload(const TransferBuffer& source, std::uint32_t source_offset,
                        const IndexBuffer& destination, std::uint32_t destination_offset,
                        std::uint32_t size, bool discard = false) = 0;

    void Upload(const TransferBuffer& source, std::uint32_t offset,
                const VertexBuffer& destination) {
        Upload(source, offset, destination, 0, destination.GetSize(), true);
    }
    void Upload(const TransferBuffer& source, std::uint32_t offset,
                const IndexBuffer& destination) {
        Upload(source, offset, destination, 0, destination.GetSize(), true);
    }

    virtual void Upload(const TransferBuffer& source, std::uint32_t offset,
                        const Texture& destination) = 0;
};

} // namespace slop
