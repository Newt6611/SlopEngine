#include "engine/renderer/upload_batch.h"

#include "engine/rhi/copy_pass.h"
#include "engine/rhi/device.h"

#include <cstring>
#include <stdexcept>

namespace slop {

void UploadBatch::add(std::span<const std::byte> data, const VertexBuffer& destination) {
    if (data.size() != destination.get_size()) {
        throw std::invalid_argument("Vertex upload must fill the destination buffer");
    }
    append(data, &destination);
}

void UploadBatch::add(std::span<const std::byte> data, const IndexBuffer& destination) {
    if (data.size() != destination.get_size()) {
        throw std::invalid_argument("Index upload must fill the destination buffer");
    }
    append(data, &destination);
}

void UploadBatch::add(std::span<const std::byte> data, const Texture& destination) {
    const auto pixels = std::uint64_t{destination.get_width()} * destination.get_height();
    if (destination.get_format() != TextureFormat::RGBA8_UNORM || pixels > UINT32_MAX / 4 ||
        data.size() != pixels * 4) {
        throw std::invalid_argument("Expected tightly packed RGBA8 pixels");
    }
    append(data, &destination);
}

void UploadBatch::append(std::span<const std::byte> data, Destination destination) {
    // A triangle's three uint16 indices occupy six bytes. Align the next copy to four.
    const auto offset = (std::uint64_t{size_} + 3) / 4 * 4;
    if (data.empty() || offset > UINT32_MAX || data.size() > UINT32_MAX - offset) {
        throw std::length_error("Empty upload or transfer buffer size limit exceeded");
    }
    copies_.push_back({data, static_cast<std::uint32_t>(offset), destination});
    size_ = static_cast<std::uint32_t>(offset + data.size());
}

void UploadBatch::record(Device& device, CopyPass& pass) {
    if (copies_.empty()) {
        return;
    }
    auto transfer = device.create_transfer_buffer(size_);
    auto mapped = transfer->map();
    for (const auto& copy : copies_) {
        std::memcpy(mapped.data() + copy.offset, copy.data.data(), copy.data.size());
    }
    transfer->unmap();

    for (const auto& copy : copies_) {
        std::visit(
            [&](const auto* destination) { pass.upload(*transfer, copy.offset, *destination); },
            copy.destination);
    }
    copies_.clear();
    size_ = 0;
}

} // namespace slop
