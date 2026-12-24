#include "engine/renderer/upload_batch.h"

#include "engine/core/logger.h"
#include "engine/rhi/copy_pass.h"
#include "engine/rhi/device.h"

#include <cstring>

namespace slop {

void UploadBatch::Add(std::span<const std::byte> data, const VertexBuffer& destination) {
    if (data.size() != destination.GetSize()) {
        log::Fatal("Vertex upload must fill the destination buffer");
    }
    Append(data, &destination);
}

void UploadBatch::Add(std::span<const std::byte> data, const IndexBuffer& destination) {
    if (data.size() != destination.GetSize()) {
        log::Fatal("Index upload must fill the destination buffer");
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
        log::Fatal("Empty upload or transfer buffer size limit exceeded");
    }
    copies_.push_back({data, static_cast<std::uint32_t>(offset), destination});
    size_ = static_cast<std::uint32_t>(offset + data.size());
}

void UploadBatch::Record(Device& device, CopyPass& pass) {
    if (copies_.empty()) {
        return;
    }
    auto transfer = device.CreateTransferBuffer(size_);
    auto mapped = transfer->Map();
    for (const auto& copy : copies_) {
        std::memcpy(mapped.data() + copy.Offset, copy.Data.data(), copy.Data.size());
    }
    transfer->Unmap();

    for (const auto& copy : copies_) {
        std::visit(
            [&](const auto* destination) { pass.Upload(*transfer, copy.Offset, *destination); },
            copy.Destination);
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
