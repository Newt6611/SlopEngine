#pragma once

namespace slop {

class IndexBuffer;
class Texture;
class TransferBuffer;
class VertexBuffer;

class CopyPass {
public:
    virtual ~CopyPass() = default;

    // Backends must keep recorded copies valid after the source wrapper leaves scope.
    virtual void upload_to_buffer(const TransferBuffer& source,
                                  const VertexBuffer& destination) = 0;
    virtual void upload_to_buffer(const TransferBuffer& source, const IndexBuffer& destination) = 0;
    virtual void upload_to_texture(const TransferBuffer& source, const Texture& destination) = 0;
};

} // namespace slop
