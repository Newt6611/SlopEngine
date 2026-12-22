#pragma once

#include <cstdint>

namespace slop {

class IndexBuffer;
class Texture;
class TransferBuffer;
class VertexBuffer;

class CopyPass {
public:
    virtual ~CopyPass() = default;

    // Offsets are in bytes. Each copy fills the entire destination.
    // Backends must keep recorded copies valid after the source wrapper leaves scope.
    virtual void upload(const TransferBuffer& source, std::uint32_t offset,
                        const VertexBuffer& destination) = 0;
    virtual void upload(const TransferBuffer& source, std::uint32_t offset,
                        const IndexBuffer& destination) = 0;
    virtual void upload(const TransferBuffer& source, std::uint32_t offset,
                        const Texture& destination) = 0;
};

} // namespace slop
