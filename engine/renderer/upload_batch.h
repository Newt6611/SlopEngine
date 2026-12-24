#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <variant>
#include <vector>

namespace slop {

class CopyPass;
class Device;
class IndexBuffer;
class Texture;
class VertexBuffer;

class UploadBatch final {
public:
    // The source bytes and destinations must stay alive until Record() returns.
    void Add(std::span<const std::byte> data, const VertexBuffer& destination);
    void Add(std::span<const std::byte> data, const IndexBuffer& destination);
    void Add(std::span<const std::byte> data, const Texture& destination);
    void Record(Device& device, CopyPass& pass);
    void Submit(Device& device);

private:
    using Destination = std::variant<const VertexBuffer*, const IndexBuffer*, const Texture*>;
    struct Copy {
        std::span<const std::byte> Data;
        std::uint32_t Offset;
        UploadBatch::Destination Destination;
    };

    void Append(std::span<const std::byte> data, Destination destination);

    std::vector<Copy> copies_;
    std::uint32_t size_ = 0;
};

} // namespace slop
