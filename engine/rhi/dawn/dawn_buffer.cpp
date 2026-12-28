#include "engine/rhi/dawn/dawn_buffer.h"

#include "engine/core/logger.h"
#include "engine/rhi/dawn/dawn_device.h"
#include "engine/rhi/dawn/dawn_texture.h"

namespace slop {
namespace {

std::uint64_t CopySize(std::uint32_t size) { return (std::uint64_t{size} + 3) & ~std::uint64_t{3}; }

wgpu::Buffer Allocate(const wgpu::Device& device, std::uint32_t size, wgpu::BufferUsage usage,
                      bool mapped = false) {
    wgpu::BufferDescriptor desc{};
    desc.size = CopySize(size);
    desc.usage = usage;
    desc.mappedAtCreation = mapped;
    wgpu::Limits limits{};
    if (!size || !device.GetLimits(&limits) || desc.size > limits.maxBufferSize)
        log::Fatal("Invalid Dawn buffer size: {}", size);
    auto buffer = device.CreateBuffer(&desc);
    if (!buffer)
        log::Fatal("Dawn buffer creation failed");
    return buffer;
}

template <typename Base> class GeometryBuffer final : public Base {
public:
    GeometryBuffer(const wgpu::Device& device, std::uint32_t size, wgpu::BufferUsage usage)
        : Device(device), Buffer(Allocate(device, size, usage | wgpu::BufferUsage::CopyDst)),
          size_(size) {}

    std::uint32_t GetSize() const override { return size_; }

    const wgpu::Device& Device;
    wgpu::Buffer Buffer;

private:
    std::uint32_t size_;
};

template <typename Base>
const wgpu::Buffer& NativeBuffer(const wgpu::Device& device, const Base& buffer) {
    const auto* geometry = dynamic_cast<const GeometryBuffer<Base>*>(&buffer);
    if (!geometry || geometry->Device.Get() != device.Get())
        log::Fatal("Expected a buffer belonging to this Dawn device");
    return geometry->Buffer;
}

class DawnTransferBuffer final : public TransferBuffer {
public:
    DawnTransferBuffer(const wgpu::Device& device, std::uint32_t size)
        : device_(device), size_(size) {
        if (!size)
            log::Fatal("Invalid transfer buffer size");
    }

    std::uint32_t GetSize() const override { return size_; }

    std::span<std::byte> Map() override {
        if (buffer_ && buffer_.GetMapState() != wgpu::BufferMapState::Unmapped)
            log::Fatal("Transfer buffer already mapped");
        // Earlier recorded copies retain their source, even before submission.
        buffer_ = Allocate(device_, size_, wgpu::BufferUsage::CopySrc, true);
        auto* bytes = static_cast<std::byte*>(buffer_.GetMappedRange());
        if (!bytes)
            log::Fatal("Dawn transfer buffer mapping failed");
        return {bytes, size_};
    }

    void Unmap() override {
        if (!buffer_ || buffer_.GetMapState() != wgpu::BufferMapState::Mapped)
            log::Fatal("Transfer buffer is not mapped");
        buffer_.Unmap();
    }

    const wgpu::Buffer& Source(const wgpu::Device& device) const {
        if (device.Get() != device_.Get() || !buffer_ ||
            buffer_.GetMapState() != wgpu::BufferMapState::Unmapped)
            log::Fatal("Expected an unmapped upload source belonging to this Dawn device");
        return buffer_;
    }

private:
    const wgpu::Device& device_;
    std::uint32_t size_;
    wgpu::Buffer buffer_;
};

class DawnCopyPass final : public CopyPass {
public:
    DawnCopyPass(const wgpu::Device& device, const wgpu::CommandEncoder& encoder, bool& active)
        : device_(device), encoder_(encoder), active_(active) {
        active_ = true;
    }
    ~DawnCopyPass() override { active_ = false; }

    void Upload(const TransferBuffer& src, std::uint32_t from, const VertexBuffer& dst,
                std::uint32_t to, std::uint32_t size, bool) override {
        Copy(src, from, dst, to, size);
    }
    void Upload(const TransferBuffer& src, std::uint32_t from, const IndexBuffer& dst,
                std::uint32_t to, std::uint32_t size, bool) override {
        Copy(src, from, dst, to, size);
    }
    void Upload(const TransferBuffer& src, std::uint32_t from, const Texture& dst) override {
        const auto* transfer = dynamic_cast<const DawnTransferBuffer*>(&src);
        const auto* texture = dynamic_cast<const DawnTexture*>(&dst);
        if (!transfer || !texture || texture->GetDevice().Get() != device_.Get() ||
            !IsRGBA8(dst.GetFormat()))
            log::Fatal("Expected a Dawn transfer buffer and RGBA8 texture for this device");
        const auto pitch = dst.GetWidth() * 4u;
        if (from % 4 || from > src.GetSize() ||
            std::uint64_t{pitch} * dst.GetHeight() > src.GetSize() - from)
            log::Fatal("Invalid Dawn texture upload range");

        wgpu::TexelCopyBufferInfo source{};
        source.buffer = transfer->Source(device_);
        source.layout.offset = from;
        wgpu::TexelCopyTextureInfo target{};
        target.texture = texture->GetNativeTexture();
        // WebGPU requires a 256-byte stride for multi-row copies. A single row
        // needs no stride, so tightly packed uploads can stay in the same buffer.
        wgpu::Extent3D extent{dst.GetWidth(), 1, 1};
        if (pitch % 256 == 0) {
            source.layout.bytesPerRow = pitch;
            extent.height = dst.GetHeight();
        }
        for (std::uint32_t y = 0; y < dst.GetHeight(); y += extent.height) {
            target.origin.y = y;
            encoder_.CopyBufferToTexture(&source, &target, &extent);
            source.layout.offset += pitch;
        }
    }

private:
    template <typename Base>
    void Copy(const TransferBuffer& src, std::uint32_t from, const Base& dst, std::uint32_t to,
              std::uint32_t size) {
        const auto* transfer = dynamic_cast<const DawnTransferBuffer*>(&src);
        if (!transfer || !size || from % 4 || to % 4 || from > src.GetSize() ||
            size > src.GetSize() - from || to > dst.GetSize() || size > dst.GetSize() - to)
            log::Fatal("Invalid Dawn buffer upload range");
        // A final uint16 index can end on a half-word. Only pad into unused storage.
        if (size % 4 && size != dst.GetSize() - to)
            log::Fatal("Unaligned Dawn copy would overwrite adjacent buffer data");
        encoder_.CopyBufferToBuffer(transfer->Source(device_), from, NativeBuffer(device_, dst), to,
                                    CopySize(size));
    }

    const wgpu::Device& device_;
    const wgpu::CommandEncoder& encoder_;
    bool& active_;
};

} // namespace

std::unique_ptr<VertexBuffer> DawnDevice::CreateVertexBuffer(std::uint32_t size) {
    return std::make_unique<GeometryBuffer<VertexBuffer>>(device_, size, wgpu::BufferUsage::Vertex);
}

std::unique_ptr<IndexBuffer> DawnDevice::CreateIndexBuffer(std::uint32_t size) {
    if (size % sizeof(std::uint16_t))
        log::Fatal("Index buffers require whole uint16 indices");
    return std::make_unique<GeometryBuffer<IndexBuffer>>(device_, size, wgpu::BufferUsage::Index);
}

std::unique_ptr<TransferBuffer> DawnDevice::CreateTransferBuffer(std::uint32_t size) {
    return std::make_unique<DawnTransferBuffer>(device_, size);
}

const wgpu::Buffer& GetDawnBuffer(const wgpu::Device& device, const VertexBuffer& buffer) {
    return NativeBuffer(device, buffer);
}

const wgpu::Buffer& GetDawnBuffer(const wgpu::Device& device, const IndexBuffer& buffer) {
    return NativeBuffer(device, buffer);
}

std::unique_ptr<CopyPass> BeginDawnCopyPass(const wgpu::Device& device,
                                            const wgpu::CommandEncoder& encoder, bool& active) {
    if (!encoder || active)
        log::Fatal("Expected an idle Dawn command encoder for a copy pass");
    return std::make_unique<DawnCopyPass>(device, encoder, active);
}

} // namespace slop
