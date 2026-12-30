#include "engine/renderer/upload_batch.h"

#include "engine/core/logger.h"
#include "engine/rhi/copy_pass.h"
#include "engine/rhi/device.h"

#include <cstring>

namespace slop {

void UploadBatch::Add(std::span<const std::byte> data, const Buffer& destination) {
    if (data.size() != destination.GetSize()) {
        log::Fatal("Upload must fill the destination buffer");
    }
    Append(data, &destination);
}

void UploadBatch::Add(std::span<const std::byte> data, const Texture& destination) {
    const auto pixels = std::uint64_t{destination.GetWidth()} * destination.GetHeight();
    if (!IsRGBA8(destination.GetFormat()) || pixels > UINT32_MAX / 4 || data.size() != pixels * 4) {
        log::Fatal("Expected tightly packed RGBA8 pixels");
    }
    Append(data, &destination);
}

void UploadBatch::Append(std::span<const std::byte> data, Destination destination) {
    // A triangle's three uint16 indices occupy six bytes. Align the next copy to four.
    const auto offset = (std::uint64_t{size_} + 3) / 4 * 4;
    if (data.empty() || offset > UINT32_MAX || data.size() > UINT32_MAX - offset) {
        log::Fatal("Empty upload or upload buffer size limit exceeded");
    }
    copies_.push_back({data, static_cast<std::uint32_t>(offset), destination});
    size_ = static_cast<std::uint32_t>(offset + data.size());
}

void UploadBatch::Record(Device& device, CopyPass& pass) {
    if (copies_.empty()) {
        return;
    }
    auto transfer = device.CreateBuffer(
        {.Size = size_, .Usage = BufferUsageFlags::MAP_WRITE | BufferUsageFlags::COPY_SRC});
    auto mapped = transfer->Map();
    for (const auto& copy : copies_) {
        std::memcpy(mapped.data() + copy.Offset, copy.Data.data(), copy.Data.size());
    }
    transfer->Unmap();

    for (const auto& copy : copies_) {
        if (std::holds_alternative<const Buffer*>(copy.Destination)) {
            const auto& buffer = *std::get<const Buffer*>(copy.Destination);
            pass.CopyBufferToBuffer(*transfer, buffer, buffer.GetSize(), copy.Offset);
        } else {
            const auto& texture = *std::get<const Texture*>(copy.Destination);
            pass.CopyBufferToTexture(*transfer, texture, copy.Offset);
        }
    }
    copies_.clear();
    size_ = 0;
}

void UploadBatch::Submit(Device& device) {
    if (copies_.empty()) {
        return;
    }
    auto commands = device.CreateCommandBuffer();
    {
        auto pass = commands->BeginCopyPass();
        Record(device, *pass);
    }
    commands->Submit();
}

} // namespace slop
