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
    // The source bytes and destinations must stay alive until record() returns.
    void add(std::span<const std::byte> data, const VertexBuffer& destination);
    void add(std::span<const std::byte> data, const IndexBuffer& destination);
    void add(std::span<const std::byte> data, const Texture& destination);
    void record(Device& device, CopyPass& pass);

private:
    using Destination = std::variant<const VertexBuffer*, const IndexBuffer*, const Texture*>;
    struct Copy {
        std::span<const std::byte> data;
        std::uint32_t offset;
        Destination destination;
    };

    void append(std::span<const std::byte> data, Destination destination);

    std::vector<Copy> copies_;
    std::uint32_t size_ = 0;
};

} // namespace slop
